#include <core/applicationservice.h>

#include <algorithm>

#include <QDebug>

#include <core/platform.h>

namespace octograb {

ApplicationService::ApplicationService(MediaLibrary library, QObject *parent)
    : QObject(parent), m_library(std::move(library))
{
    // 启动即重建：库目录是唯一事实来源，内存索引只是它的缓存，所以每次起来都从目录扫一遍，
    // 不继承上一次进程留下的任何状态。放在构造函数里而不是留给调用方，是因为忘掉这一步的
    // 后果是「库看起来空了」，而不是一个报错。
    m_library.rebuild();
}

void ApplicationService::addAdapter(BackendAdapter *adapter)
{
    connect(adapter,
            &BackendAdapter::resolved,
            this,
            [this](const QUrl &requestUrl, const QList<MediaEntry> &entries) {
                // 解析是异步子进程：过期的一次解析不能覆盖当前请求的结果。
                if (requestUrl != m_pendingResolveUrl)
                    return;
                // 在飞的那一次到此结束（哪怕一条都没解析出来）：不清掉这个标记，
                // 界面就会一直停在骨架行上。
                m_pendingResolveUrl.clear();
                m_resolveFailureReason.clear();

                m_resolvedEntries.clear();
                m_resolvedEntries.reserve(entries.size());
                for (const MediaEntry &entry : entries)
                    m_resolvedEntries.append(
                        RoutedEntry{entry, routesFor(entry.sourceUrl, entry.platform)});

                emit resolvedEntriesChanged();
                emit resolvingChanged();
            });

    connect(adapter,
            &BackendAdapter::resolveFailed,
            this,
            [this, adapter](const ResolveFailure &failure) {
                if (failure.requestUrl != m_pendingResolveUrl)
                    return;

                // 专用后端没解析出来就换通用后端再解析一次。回退是既成事实而不是待办，
                // 用户不需要做任何事，界面上也不单独标（ui.md 状态与反馈 1）。
                BackendAdapter *fallback = genericFallback(adapter, failure.requestUrl);
                if (fallback && fallback->canResolve()) {
                    fallback->resolve(failure.requestUrl);
                    return;
                }

                m_pendingResolveUrl.clear();
                m_resolvedEntries.clear();
                m_resolveFailureReason = failure.reason;
                emit resolvedEntriesChanged();
                emit resolvingChanged();
            });

    connect(adapter,
            &BackendAdapter::downloadProgressed,
            this,
            &ApplicationService::downloadProgressed);

    connect(adapter,
            &BackendAdapter::downloadCompleted,
            this,
            [this, adapter](const DownloadOutcome &outcome) {
                takeInFlight(adapter, outcome.platform, outcome.contentId);

                const auto candidate =
                    std::ranges::find_if(m_resolvedEntries,
                                         [&outcome](const RoutedEntry &routed) {
                                             return routed.entry.platform == outcome.platform
                                                    && routed.entry.contentId == outcome.contentId;
                                         });
                if (candidate == m_resolvedEntries.cend())
                    return;
                if (!m_library.ingest(candidate->entry, outcome.stagedFilePath, outcome.provenance))
                    return;

                emit libraryChanged();
            });

    connect(adapter,
            &BackendAdapter::downloadFailed,
            this,
            [this, adapter](const DownloadFailure &failure) {
                const auto attempt = takeInFlight(adapter, failure.platform, failure.contentId);
                // 没有这次尝试的记录：迟到的失败不该再触发任何动作。
                if (!attempt)
                    return;

                if (BackendAdapter *fallback = genericFallback(adapter, attempt->entry.sourceUrl)) {
                    m_inFlight.append(InFlight{fallback, attempt->entry, attempt->tier});
                    fallback->download(attempt->entry, attempt->tier);
                    return;
                }

                emit downloadFailed(failure);
            });

    m_adapters.append(adapter);
}

void ApplicationService::addWeChatAdapter(WeChatAdapter *adapter)
{
    connect(adapter,
            &WeChatAdapter::artifactReady,
            this,
            [this](const ProxyArtifact &artifact) {
                // 条目候选是适配器从产物本身认出来的（没有解析那一步），所以这里不再去
                // 已解析的列表里找它，直接入库。入库失败只留一条日志：文件还在临时区里，
                // 下一次启动会重扫一遍再给一次机会，比在界面上刷一条"入库失败"更有用。
                if (!m_library.ingest(artifact.entry,
                                      artifact.stagedFilePath,
                                      artifact.provenance)) {
                    qWarning() << "微信产物没能入库:" << artifact.stagedFilePath;
                    return;
                }
                emit libraryChanged();
            });
}

const MediaLibrary &ApplicationService::library() const
{
    return m_library;
}

const QList<RoutedEntry> &ApplicationService::resolvedEntries() const
{
    return m_resolvedEntries;
}

bool ApplicationService::isResolving() const
{
    return !m_pendingResolveUrl.isEmpty();
}

QString ApplicationService::resolveFailureReason() const
{
    return m_resolveFailureReason;
}

bool ApplicationService::setRouteDefault(const QString &platform, BackendId backend)
{
    if (!m_router.setDefaultBackend(platform, backend))
        return false;

    recomputeRoutes();
    return true;
}

BackendId ApplicationService::routeDefault(const QString &platform) const
{
    return m_router.backendForPlatform(platform);
}

QList<BackendId> ApplicationService::candidateBackends(const QUrl &sampleUrl) const
{
    QList<BackendId> candidates;
    if (!sampleUrl.isValid())
        return candidates;

    for (BackendAdapter *adapter : m_adapters) {
        if (adapter->accepts(sampleUrl))
            candidates.append(adapter->id());
    }
    return candidates;
}

void ApplicationService::setLibraryDirectory(const QString &directory)
{
    if (directory.isEmpty() || m_library.directory() == directory)
        return;

    // 换目录不搬文件：库目录是唯一事实来源，搬文件等于替用户做一次他没要求的迁移，
    // 而"旧目录里那批怎么办"只有用户答得了。
    m_library.setDirectory(directory);
    m_library.rebuild();
    emit libraryChanged();
}

void ApplicationService::backendsChanged()
{
    recomputeRoutes();
}

bool ApplicationService::resolveUrl(const QUrl &url)
{
    // 解析走路由顺序里第一个「能只解析不下载」的适配器：douyin-downloader 的 CLI 一跑就是
    // 下载，让它解析等于偷偷替用户下了一次，所以它的适配器答 canResolve() == false。
    BackendAdapter *adapter = nullptr;
    for (BackendAdapter *candidate : adaptersInRouteOrder(url, platformForUrl(url))) {
        if (candidate->canResolve()) {
            adapter = candidate;
            break;
        }
    }
    if (!adapter)
        return false;

    m_resolvedEntries.clear();
    m_resolveFailureReason.clear();
    m_pendingResolveUrl = url;
    // 两个通知都必须在 adapter->resolve() 之前发：同步的假适配器会在这一句里就把结果发完。
    emit resolvedEntriesChanged();
    emit resolvingChanged();

    adapter->resolve(url);
    return true;
}

bool ApplicationService::download(const MediaEntry &entry,
                                  const TierSelection &tier,
                                  std::optional<BackendId> backend)
{
    BackendAdapter *adapter = nullptr;
    if (backend) {
        adapter = adapterWithId(*backend);
    } else {
        const QList<BackendAdapter *> ordered =
            adaptersInRouteOrder(entry.sourceUrl, entry.platform);
        adapter = ordered.isEmpty() ? nullptr : ordered.first();
    }
    // 覆盖指到一个接不了这条链接的后端上不生效：界面只列候选，但服务层不能假设界面列对了。
    if (!adapter || !adapter->accepts(entry.sourceUrl))
        return false;

    m_inFlight.append(InFlight{adapter, entry, tier});
    adapter->download(entry, tier);
    return true;
}

bool ApplicationService::removeFromLibrary(const QString &libraryPath)
{
    if (!m_library.remove(libraryPath))
        return false;

    emit libraryChanged();
    return true;
}

QList<BackendAdapter *> ApplicationService::adaptersInRouteOrder(const QUrl &url,
                                                                 const QString &platform) const
{
    QList<BackendAdapter *> ordered;
    const BackendId routed = m_router.backendForPlatform(platform);
    if (BackendAdapter *chosen = adapterWithId(routed); chosen && chosen->accepts(url))
        ordered.append(chosen);

    // 路由表选定的那个之外的候选一律排在后面：专用后端优先于通用后端靠的是表的默认值，
    // 不是注册顺序，所以注册顺序在这里只决定「其余那几个」谁先谁后。
    for (BackendAdapter *candidate : m_adapters) {
        if (candidate->id() == routed || !candidate->accepts(url))
            continue;
        ordered.append(candidate);
    }
    return ordered;
}

BackendAdapter *ApplicationService::adapterWithId(BackendId id) const
{
    const auto adapter =
        std::ranges::find_if(m_adapters, [id](BackendAdapter *candidate) {
            return candidate->id() == id;
        });
    return adapter == m_adapters.cend() ? nullptr : *adapter;
}

BackendAdapter *ApplicationService::genericFallback(BackendAdapter *failed, const QUrl &url) const
{
    // 回退只有一个方向：专用 → 通用。反过来不叫回退，通用后端失败时没别的可退。
    if (failed->id() == kGenericBackend)
        return nullptr;

    BackendAdapter *generic = adapterWithId(kGenericBackend);
    if (!generic || !generic->accepts(url))
        return nullptr;
    return generic;
}

QList<Provenance> ApplicationService::routesFor(const QUrl &url, const QString &platform) const
{
    QList<Provenance> routes;
    const auto ordered = adaptersInRouteOrder(url, platform);
    routes.reserve(ordered.size());
    for (BackendAdapter *adapter : ordered)
        routes.append(adapter->provenanceFor(platform));
    return routes;
}

void ApplicationService::recomputeRoutes()
{
    if (m_resolvedEntries.isEmpty())
        return;

    for (RoutedEntry &routed : m_resolvedEntries)
        routed.routes = routesFor(routed.entry.sourceUrl, routed.entry.platform);
    emit resolvedEntriesChanged();
}

std::optional<ApplicationService::InFlight> ApplicationService::takeInFlight(
    BackendAdapter *adapter,
    const QString &platform,
    const QString &contentId)
{
    const auto attempt = std::ranges::find_if(m_inFlight,
                                              [&](const InFlight &candidate) {
                                                  return candidate.adapter == adapter
                                                         && candidate.entry.platform == platform
                                                         && candidate.entry.contentId == contentId;
                                              });
    if (attempt == m_inFlight.cend())
        return std::nullopt;

    InFlight taken = std::move(*attempt);
    m_inFlight.erase(attempt);
    return taken;
}

} // namespace octograb
