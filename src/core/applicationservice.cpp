#include <core/applicationservice.h>

#include <algorithm>

namespace octograb {

ApplicationService::ApplicationService(MediaLibrary library, QObject *parent)
    : QObject(parent), m_library(std::move(library))
{
}

void ApplicationService::addAdapter(BackendAdapter *adapter)
{
    connect(adapter, &BackendAdapter::resolved, this, [this](const QList<MediaEntry> &entries) {
        m_resolvedEntries = entries;
    });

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

bool ApplicationService::resolveUrl(const QUrl &url)
{
    BackendAdapter *adapter = adapterFor(url);
    if (!adapter)
        return false;

    m_resolvedEntries.clear();
    adapter->resolve(url);
    return true;
}

bool ApplicationService::download(const MediaEntry &entry)
{
    BackendAdapter *adapter = adapterFor(entry.sourceUrl);
    if (!adapter)
        return false;

    adapter->download(entry);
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
