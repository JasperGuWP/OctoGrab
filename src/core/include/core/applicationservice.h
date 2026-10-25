#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

#include <core/backendadapter.h>
#include <core/medialibrary.h>
#include <core/tier.h>

namespace octograb {

// 应用服务层：主接缝。对外只暴露用户动作与媒体库状态，适配器在其后注入。
class ApplicationService : public QObject
{
    Q_OBJECT
public:
    explicit ApplicationService(MediaLibrary library, QObject *parent = nullptr);

    // 适配器注入点。
    void addAdapter(BackendAdapter *adapter);

    const MediaLibrary &library() const;
    const QList<MediaEntry> &resolvedEntries() const;

    // 用户动作。没有适配器接受该 URL 时返回 false。
    bool resolveUrl(const QUrl &url);
    bool download(const MediaEntry &entry, const TierSelection &tier);

signals:
    void libraryChanged();
    void downloadProgressed(const DownloadProgress &progress);

private:
    BackendAdapter *adapterFor(const QUrl &url) const;

    MediaLibrary m_library;
    QList<BackendAdapter *> m_adapters;
    QList<MediaEntry> m_resolvedEntries;
    QUrl m_pendingResolveUrl;
};

} // namespace octograb
