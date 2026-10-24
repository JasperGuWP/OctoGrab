#pragma once

#include <QList>
#include <QString>

#include <core/backendadapter.h>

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
    void download(const MediaEntry &entry) override;

    void scriptResolution(QList<MediaEntry> entries);

private:
    BackendId m_id;
    QString m_acceptedHost;
    QString m_stagingDirectory;
    QList<MediaEntry> m_scriptedResolution;
    bool m_watermarkFree = true;
};

} // namespace octograb
