#pragma once

#include <optional>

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

    // 脚本化失败：这一个适配器在被叫到时报失败而不是成功。回退与出处的断言全靠它——
    // 真风控不来就不来，测试不能等它。两个动作各自独立，好覆盖「解析失败但下载能成」这种组合。
    void scriptResolveFailure(QString reason);
    void scriptDownloadFailure(QString reason);

    // 这个后端在这个平台上会报的出处。默认 {自己的 id, 无水印}；「通用后端在抖音上带水印」
    // 那一条规则属于真适配器，假适配器不内置它，要哪个答案由测试显式脚本进来。
    void scriptProvenance(Provenance provenance);

    // 最近一次 download 收到的档位。档位翻译发生在适配器内部，主接缝只负责把用户的选择递进来。
    const std::optional<TierSelection> &lastRequestedTier() const;

private:
    BackendId m_id;
    QString m_acceptedHost;
    QString m_stagingDirectory;
    QList<MediaEntry> m_scriptedResolution;
    bool m_holdResolution = false;
    QString m_resolveFailureReason;
    QString m_downloadFailureReason;
    Provenance m_provenance;
    std::optional<TierSelection> m_lastRequestedTier;
};

} // namespace octograb
