#pragma once

#include <optional>

#include <QList>
#include <QObject>
#include <QUrl>

#include <core/backendid.h>
#include <core/mediaentry.h>
#include <core/tier.h>

namespace octograb {

// 下载进度事件。数值一律照后端报的原样传，不做补间也不做估算：
// 界面直接显示，速度读数才不会滞后于真实进度。
struct DownloadProgress {
    QString platform;
    QString contentId;
    qint64 downloadedBytes = 0;
    std::optional<qint64> totalBytes;
    std::optional<double> bytesPerSecond;
    std::optional<int> secondsRemaining;
};

// 下载完成事件：产物仍在临时区，出处已由适配器确定。
struct DownloadOutcome {
    QString platform;
    QString contentId;
    QString stagedFilePath;
    Provenance provenance;
};

// 适配器：封装单个后端、向其实现统一接口的模块。每个后端独享一个适配器。
// 适配器在其内部完成档位翻译、后端参数构造与后端原始输出解析，向上只报告统一的事件。
//
// 与 ADR-0002 冲突，显式记下而非静默覆盖：下面这个形状只覆盖「可 URL 驱动」的后端
// （解析 URL → 条目列表，下载条目 → 完成事件）。微信适配器是代理模式，既不实现这两个
// 动作，其产物也没有 URL 与内容 ID，因此进不了这个接口、也进不了按 sourceUrl 分派的服务层。
// 接入微信后端时需要另一种适配器形状，届时再按真实需求设计，不在此预先抽象。
class BackendAdapter : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    virtual BackendId id() const = 0;

    // 适配器按平台声明自己处理哪些 URL，主程序据此把链接分派给某个适配器。
    virtual bool accepts(const QUrl &url) const = 0;

    // 两个动作都是异步的：返回后结果由下面的事件送达，事件里回带请求 URL，
    // 使调用方能丢弃已经过期（被更新的一次请求取代）的结果。
    virtual void resolve(const QUrl &url) = 0;
    virtual void download(const MediaEntry &entry, const TierSelection &tier) = 0;

signals:
    void resolved(const QUrl &requestUrl, const QList<MediaEntry> &entries);
    void downloadProgressed(const DownloadProgress &progress);
    void downloadCompleted(const DownloadOutcome &outcome);
};

} // namespace octograb

// 进度事件要能跨 QSignalSpy 与（将来）C++/QML 边界传递。
Q_DECLARE_METATYPE(octograb::DownloadProgress)
