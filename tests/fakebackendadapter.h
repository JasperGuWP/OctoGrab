#pragma once

#include <optional>
#include <utility>

#include <QList>
#include <QString>

#include <core/backendadapter.h>
#include <core/tier.h>

namespace octograb {

// 按脚本发事件的假适配器。替代真实后端，使主接缝测试不依赖网络、真实进程与平台风控。
class FakeBackendAdapter : public BackendAdapter
{
    Q_OBJECT
public:
    FakeBackendAdapter(BackendId id,
                       QString acceptedHost,
                       QString stagingDirectory,
                       QObject *parent = nullptr);

    BackendId id() const override;
    bool accepts(const QUrl &url) const override;
    Provenance provenanceFor(const QString &platform) const override;

    void resolve(const QUrl &url) override;
    void download(const MediaEntry &entry, const TierSelection &tier) override;

    void scriptResolution(QList<MediaEntry> entries);

    // 默认同步应答（一调用 resolve 就把结果发完）。要断言「有一次解析在飞」这个中间态，
    // 就得让它先不应答，由测试自己挑时机 emit resolved。
    void holdResolution(bool hold);

    // 下载那一边同一个手法：挂住之后 download() 只把这一条记下来、不发任何事件，
    // 由测试用 completeNextDownload() 挑时机走完。批量的队列与并发上限只能这么看见——
    // 同步应答的假适配器会让整批在一次调用里跑完，队列根本不成形。
    void holdDownload(bool hold);
    // 到目前为止真被叫到几次 download()（挂住的也算：那正是「起了几个子进程」的对应物）。
    int startedDownloads() const;
    // 让最早挂住的那一条走完：产物落临时区、发进度、发完成。没有挂住的就什么都不做。
    void completeNextDownload();
    bool hasHeldDownloads() const;

    // 脚本化失败：这一个适配器在被叫到时报失败而不是成功。回退与出处的断言全靠它——
    // 真风控不来就不来，测试不能等它。两个动作各自独立，好覆盖「解析失败但下载能成」这种组合。
    void scriptResolveFailure(QString reason);
    void scriptDownloadFailure(QString reason);

    // 这个后端在这个平台上会报的出处。默认 {自己的 id, 无水印}；「通用后端在抖音上带水印」
    // 那一条规则属于真适配器，假适配器不内置它，要哪个答案由测试显式脚本进来。
    void scriptProvenance(Provenance provenance);

    // 档位可用性（票 06）。默认全支持，测试按需把某一档标成不可用并给出原因——
    // 真适配器里那份知识属于它自己（douyin 没有音频档、质量阶梯最高 1440p），
    // 假适配器不内置，要哪个答案由测试脚本进来。
    void scriptMediaTypeSupport(MediaType mediaType, TierSupport support);
    void scriptQualitySupport(QualityTier quality, TierSupport support);

    TierSupport supportsMediaType(MediaType mediaType) const override;
    TierSupport supportsQuality(QualityTier quality) const override;

    // 最近一次 download 收到的档位。档位翻译发生在适配器内部，主接缝只负责把用户的选择递进来。
    const std::optional<TierSelection> &lastRequestedTier() const;

private:
    void completeDownload(const MediaEntry &entry);

    BackendId m_id;
    QString m_acceptedHost;
    QString m_stagingDirectory;
    QList<MediaEntry> m_scriptedResolution;
    bool m_holdResolution = false;
    bool m_holdDownload = false;
    QList<MediaEntry> m_heldDownloads;
    int m_startedDownloads = 0;
    QString m_resolveFailureReason;
    QString m_downloadFailureReason;
    Provenance m_provenance;
    // 只记被标成不可用的那些档：支持是默认答案，不必逐档存一份。
    QList<std::pair<MediaType, TierSupport>> m_mediaTypeSupport;
    QList<std::pair<QualityTier, TierSupport>> m_qualitySupport;
    std::optional<TierSelection> m_lastRequestedTier;
};

} // namespace octograb
