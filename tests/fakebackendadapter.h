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

    void resolve(const QUrl &url) override;
    void download(const MediaEntry &entry, const TierSelection &tier) override;

    void scriptResolution(QList<MediaEntry> entries);

    // 默认同步应答（一调用 resolve 就把结果发完）。要断言「有一次解析在飞」这个中间态，
    // 就得让它先不应答，由测试自己挑时机 emit resolved。
    void holdResolution(bool hold);

    // 最近一次 download 收到的档位。档位翻译发生在适配器内部，主接缝只负责把用户的选择递进来。
    const std::optional<TierSelection> &lastRequestedTier() const;

private:
    BackendId m_id;
    QString m_acceptedHost;
    QString m_stagingDirectory;
    QList<MediaEntry> m_scriptedResolution;
    bool m_holdResolution = false;
    std::optional<TierSelection> m_lastRequestedTier;
    bool m_watermarkFree = true;
};

} // namespace octograb
