#include <core/applicationservice.h>

#include <algorithm>

#include <QDebug>
#include <QFile>

#include <core/platform.h>

namespace octograb {

namespace {

// 同时在飞的下载上限。批量是「一次用户动作收下几百条」，不是「一次起几百个子进程」：
// 后端会被平台限流，磁盘与内存也扛不住，而用户看得见的是三条在动、其余排队。
// 3 是桌面下载器的通行值（对标的 4K Video Downloader+ 同款默认）。
constexpr int kMaxConcurrentDownloads = 3;

} // namespace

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
                for (const MediaEntry &entry : entries) {
                    m_resolvedEntries.append(
                        RoutedEntry{entry,
                                    routesFor(entry.sourceUrl, entry.platform),
                                    // 已处理（CONTEXT.md）：去重键已在库里。界面上的默认
                                    // 勾选照它走，所以重跑同一个合集不会重复下载（spec 故事 9）。
                                    m_library.contains(entry.platform, entry.contentId)});
                }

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
                const auto attempt = takeRunning(adapter, outcome.platform, outcome.contentId);
                // 没有这次尝试的记录：迟到的完成不该入库。
                if (!attempt)
                    return;

                // 入库的候选用这次尝试自己记着的条目，而不是去已解析列表里找：
                // 用户中途粘了新链接会把解析结果整个换掉，那时产物仍然要入库——
                // 它是这一次尝试下出来的，元数据也是它自己带来的。
                if (m_library.ingest(attempt->entry, outcome.stagedFilePath, outcome.provenance)) {
                    // 入库改变了去重键的命中情况：同一次解析里剩下的同内容条目
                    //（一个合集里出现两遍的那种）现在也是已处理的了。
                    recomputeProcessed();
                    emit libraryChanged();
                }

                // 腾出来的名额给队列里的下一条。入库成不成都要接着跑：
                // 一条产物取不到就把整批卡死，用户看到的是「剩下的一直在排队」。
                pumpQueue();
            });

    connect(adapter,
            &BackendAdapter::downloadFailed,
            this,
            [this, adapter](const DownloadFailure &failure) {
                const auto attempt = takeRunning(adapter, failure.platform, failure.contentId);
                // 没有这次尝试的记录：迟到的失败不该再触发任何动作。
                if (!attempt)
                    return;

                if (BackendAdapter *fallback = genericFallback(adapter, attempt->entry.sourceUrl)) {
                    // 回退占用的是同一个名额：它还是这一条的同一次下载，不额外排队。
                    m_running.append(Attempt{fallback, attempt->entry, attempt->tier});
                    fallback->download(attempt->entry, attempt->tier);
                    return;
                }

                emit downloadFailed(failure);
                pumpQueue();
            });

    m_adapters.append(adapter);
}

void ApplicationService::addWeChatAdapter(WeChatAdapter *adapter)
{
    connect(adapter,
            &WeChatAdapter::artifactReady,
            this,
            [this](const ProxyArtifact &artifact) {
                // 去重键命中就跳过入库（票 08 留给本票的决定）。视频号产物没有 URL 与内容 ID，
                // 它的键是文件内容的哈希，所以命中就是「库里已经有一份字节完全相同的」——
                // 那不是同一条内容的另一个版本，就是同一条内容的第二次下载。
                // 临时区里那份要删掉：留着它每次启动重扫都会被再报一次，而它没有任何用处。
                //
                // URL 驱动的那条路不做这个跳过：同一个内容 ID 换一个后端或换一个档位下到的
                // 是另一份产物（无水印 / 带水印、1080p / 720p），spec 要它们共存。
                if (m_library.contains(artifact.entry.platform, artifact.entry.contentId)) {
                    if (!QFile::remove(artifact.stagedFilePath))
                        qWarning() << "微信的重复产物没删掉，下次启动还会被报一次:"
                                   << artifact.stagedFilePath;
                    return;
                }

                // 条目候选是适配器从产物本身认出来的（没有解析那一步），所以这里不再去
                // 已解析的列表里找它，直接入库。入库失败只留一条日志：文件还在临时区里，
                // 下一次启动会重扫一遍再给一次机会，比在界面上刷一条"入库失败"更有用。
                if (!m_library.ingest(artifact.entry,
                                      artifact.stagedFilePath,
                                      artifact.provenance)) {
                    qWarning() << "微信产物没能入库:" << artifact.stagedFilePath;
                    return;
                }
                recomputeProcessed();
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

QList<BackendAdapter *> ApplicationService::routedAdapters() const
{
    QList<BackendAdapter *> routed;
    for (const RoutedEntry &entry : m_resolvedEntries) {
        // routes 为空 = 没有后端接这一条，它对可用性没有意见（那条下载本来也起不来）。
        if (entry.routes.isEmpty())
            continue;
        if (BackendAdapter *adapter = adapterWithId(entry.routes.first().backend);
            adapter && !routed.contains(adapter))
            routed.append(adapter);
    }
    return routed;
}

TierSupport ApplicationService::mediaTypeSupport(MediaType mediaType) const
{
    // 第一个说"不"的后端赢，连同它给的原因：界面上灰掉的那一项要能说出为什么，
    // 而原因归适配器翻译（与失败原因同一个分工）。
    for (const BackendAdapter *adapter : routedAdapters()) {
        const TierSupport support = adapter->supportsMediaType(mediaType);
        if (!support.supported)
            return support;
    }
    return {};
}

TierSupport ApplicationService::qualitySupport(QualityTier quality) const
{
    for (const BackendAdapter *adapter : routedAdapters()) {
        const TierSupport support = adapter->supportsQuality(quality);
        if (!support.supported)
            return support;
    }
    return {};
}

void ApplicationService::setLibraryDirectory(const QString &directory)
{
    if (directory.isEmpty() || m_library.directory() == directory)
        return;

    // 换目录不搬文件：库目录是唯一事实来源，搬文件等于替用户做一次他没要求的迁移，
    // 而"旧目录里那批怎么办"只有用户答得了。
    m_library.setDirectory(directory);
    m_library.rebuild();
    recomputeProcessed();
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
    // 单条就是批量里的一条：走同一条路，队列与覆盖的处理才不会分成两套。
    return !downloadBatch({DownloadRequest{entry, backend}}, tier).isEmpty();
}

QList<DownloadRequest> ApplicationService::downloadBatch(const QList<DownloadRequest> &requests,
                                                        const TierSelection &tier)
{
    QList<DownloadRequest> accepted;
    for (const DownloadRequest &request : requests) {
        if (BackendAdapter *adapter = adapterForEntry(request.entry, request.backend)) {
            m_queued.append(Attempt{adapter, request.entry, tier});
            accepted.append(request);
        }
    }
    // 排完再泵一次，不是每收一条泵一次：一次用户动作就是一个批次，
    // 谁先起由入队顺序决定，不由「哪一条恰好赶上还有空名额」决定。
    pumpQueue();
    return accepted;
}

bool ApplicationService::removeFromLibrary(const QString &libraryPath)
{
    if (!m_library.remove(libraryPath))
        return false;

    // 删掉之后那个去重键可能就不在库里了：已经解析出来的条目要变回「未处理」，
    // 界面上那一行才重新可以勾选。
    recomputeProcessed();
    emit libraryChanged();
    return true;
}

BackendAdapter *ApplicationService::adapterForEntry(const MediaEntry &entry,
                                                    std::optional<BackendId> backend) const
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
        return nullptr;
    return adapter;
}

void ApplicationService::pumpQueue()
{
    // 条件是每一轮重新算的，所以同步应答的假适配器在下载里就把完成事件发完、
    // 并在这一句里递归回来泵一次，也不会把在飞的数量顶过上限。
    while (m_running.size() < kMaxConcurrentDownloads && !m_queued.isEmpty()) {
        const Attempt next = m_queued.takeFirst();
        // 先记账再启动：同步应答的适配器会在 download() 里就把完成事件发完，
        // 那时 takeRunning 要能找到这一条。
        m_running.append(next);
        next.adapter->download(next.entry, next.tier);
    }
}

void ApplicationService::recomputeProcessed()
{
    if (m_resolvedEntries.isEmpty())
        return;

    for (RoutedEntry &routed : m_resolvedEntries) {
        routed.processed =
            m_library.contains(routed.entry.platform, routed.entry.contentId);
    }
    emit resolvedEntriesChanged();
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

std::optional<ApplicationService::Attempt> ApplicationService::takeRunning(
    BackendAdapter *adapter,
    const QString &platform,
    const QString &contentId)
{
    const auto attempt = std::ranges::find_if(m_running,
                                              [&](const Attempt &candidate) {
                                                  return candidate.adapter == adapter
                                                         && candidate.entry.platform == platform
                                                         && candidate.entry.contentId == contentId;
                                              });
    if (attempt == m_running.cend())
        return std::nullopt;

    Attempt taken = std::move(*attempt);
    m_running.erase(attempt);
    return taken;
}

} // namespace octograb
