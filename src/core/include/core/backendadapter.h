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

// 解析失败。requestUrl 让调用方能丢弃已经过期（被更新的一次请求取代）的失败。
struct ResolveFailure {
    QUrl requestUrl;
    QString reason;
};

// 下载失败。platform + contentId 认条目，与完成事件同一把钥匙。
struct DownloadFailure {
    QString platform;
    QString contentId;
    QString reason;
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

    // 能不能只解析不下载。douyin-downloader 的 CLI 一跑就是下载，上游没有「只取元数据」
    // 那一步，所以它的适配器答 false：解析让给通用后端，下载才轮到它。默认 true。
    virtual bool canResolve() const { return true; }

    // 这个后端在这个平台上下到的东西，出处会是什么。下载完成事件里报的就是它，界面在还没
    // 下载时也照它显示那一格——同一个适配器算两次，预告与既成事实不会跑偏。
    virtual Provenance provenanceFor(const QString &platform) const = 0;

    // 这个后端支不支持某一档（spec 档位节：某档是否可用随当前路由到的后端动态变化）。
    //
    // 默认全支持：不支持是例外，由那个适配器自己说——它是唯一知道自己能把档位翻译成什么
    // 后端参数的人（douyin 没有音频档、质量阶梯最高 1440p）。服务层不维护一张跨后端的表，
    // 否则加一个后端就要改两处，而漏掉的那一处表现为"选了但没兑现"。
    virtual TierSupport supportsMediaType(MediaType mediaType) const
    {
        Q_UNUSED(mediaType);
        return {};
    }
    virtual TierSupport supportsQuality(QualityTier quality) const
    {
        Q_UNUSED(quality);
        return {};
    }

    // 两个动作都是异步的：返回后结果由下面的事件送达，事件里回带请求 URL，
    // 使调用方能丢弃已经过期（被更新的一次请求取代）的结果。
    virtual void resolve(const QUrl &url) = 0;
    virtual void download(const MediaEntry &entry, const TierSelection &tier) = 0;

signals:
    void resolved(const QUrl &requestUrl, const QList<MediaEntry> &entries);
    void downloadProgressed(const DownloadProgress &progress);
    void downloadCompleted(const DownloadOutcome &outcome);

    // 失败一律带一句适配器翻译好的原因。ui.md 把文案格式定死了（<出了什么>。<你可以怎么办>，
    // 两句封顶），并禁止贴后端 stderr 与错误代码——翻译归适配器，界面只消费翻译结果。
    void resolveFailed(const ResolveFailure &failure);
    void downloadFailed(const DownloadFailure &failure);
};

} // namespace octograb

// 这些事件要能跨 QSignalSpy 与（将来）C++/QML 边界传递。
Q_DECLARE_METATYPE(octograb::DownloadProgress)
Q_DECLARE_METATYPE(octograb::DownloadOutcome)
Q_DECLARE_METATYPE(octograb::ResolveFailure)
Q_DECLARE_METATYPE(octograb::DownloadFailure)
