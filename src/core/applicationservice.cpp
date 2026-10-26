#include <core/applicationservice.h>

#include <algorithm>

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
                m_resolvedEntries = entries;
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
            [this](const DownloadOutcome &outcome) {
                const auto candidate =
                    std::ranges::find_if(m_resolvedEntries,
                                         [&outcome](const MediaEntry &entry) {
                                             return entry.platform == outcome.platform
                                                    && entry.contentId == outcome.contentId;
                                         });
                if (candidate == m_resolvedEntries.cend())
                    return;
                if (!m_library.ingest(*candidate, outcome.stagedFilePath, outcome.provenance))
                    return;

                emit libraryChanged();
            });

    m_adapters.append(adapter);
}

const MediaLibrary &ApplicationService::library() const
{
    return m_library;
}

const QList<MediaEntry> &ApplicationService::resolvedEntries() const
{
    return m_resolvedEntries;
}

bool ApplicationService::isResolving() const
{
    return !m_pendingResolveUrl.isEmpty();
}

bool ApplicationService::resolveUrl(const QUrl &url)
{
    BackendAdapter *adapter = adapterFor(url);
    if (!adapter)
        return false;

    m_resolvedEntries.clear();
    m_pendingResolveUrl = url;
    // 两个通知都必须在 adapter->resolve() 之前发：同步的假适配器会在这一句里就把结果发完。
    emit resolvedEntriesChanged();
    emit resolvingChanged();

    adapter->resolve(url);
    return true;
}

bool ApplicationService::download(const MediaEntry &entry, const TierSelection &tier)
{
    BackendAdapter *adapter = adapterFor(entry.sourceUrl);
    if (!adapter)
        return false;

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

BackendAdapter *ApplicationService::adapterFor(const QUrl &url) const
{
    const auto adapter = std::ranges::find_if(m_adapters,
                                              [&url](BackendAdapter *candidate) {
                                                  return candidate->accepts(url);
                                              });
    return adapter == m_adapters.cend() ? nullptr : *adapter;
}

} // namespace octograb
