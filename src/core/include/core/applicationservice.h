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

    // 有一次解析在飞。界面据此显示骨架行，而这个状态只能由服务层给：真适配器是异步的、
    // 测试里的假适配器是同步的，调用方按「调用前设真、事件里设假」推断，在同步那条路上
    // 会在事件已经发完之后才把标志立起来，于是永远收不了尾。
    bool isResolving() const;

    // 用户动作。没有适配器接受该 URL 时返回 false。
    bool resolveUrl(const QUrl &url);
    bool download(const MediaEntry &entry, const TierSelection &tier);
    // 删除条目：库路径在库里唯一，就拿它认条目（界面递行号的话，模型一重排行号就指错人）。
    // 媒体文件与 sidecar 一起移除；删不掉时返回 false，条目留在库里。
    bool removeFromLibrary(const QString &libraryPath);

signals:
    void resolvingChanged();
    // 解析出的条目列表变了：一次新解析开始时清空、解析结果到达时重填。
    // QML 绑不上 const 引用，条目列表要有通知才算能被界面消费。
    void resolvedEntriesChanged();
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
