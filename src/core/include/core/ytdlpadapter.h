#pragma once

#include <QString>
#include <QStringList>

#include <core/backendadapter.h>
#include <core/tier.h>

class QProcess;

namespace octograb {

// yt-dlp 适配器：通用后端。进程外驱动 yt-dlp 可执行文件，不链接、不 fork、不 vendoring（ADR-0001）。
// 档位翻译、后端参数构造与原始输出解析都在 ytdlpoutput 里，那里是纯函数、可用录制 fixture 测；
// 这一层只负责起进程、喂参数、把输出接回统一事件。
class YtDlpAdapter : public BackendAdapter
{
    Q_OBJECT
public:
    // 可执行文件位置由设置项手动指定（本票没有自动供给，那是票 07）；
    // 临时区也由外面给：产物落哪儿不该由适配器自己决定。
    YtDlpAdapter(QString executablePath,
                 QString ffmpegLocation,
                 QString stagingDirectory,
                 QObject *parent = nullptr);

    BackendId id() const override;
    bool accepts(const QUrl &url) const override;
    Provenance provenanceFor(const QString &platform) const override;

    void resolve(const QUrl &url) override;
    void download(const MediaEntry &entry, const TierSelection &tier) override;

    // 供给刚装好一份托管副本、或用户在设置页改了路径时换掉它。
    // 已经起来的进程不受影响（它们的程序名早就传给了系统），改的是下一次起哪个。
    void setExecutablePath(const QString &executablePath);
    const QString &executablePath() const;
    // 托管 yt-dlp 配托管 ffmpeg 时由 AppSession 递进来；下载参数会带上
    // --ffmpeg-location，合流不再依赖用户 PATH 上碰巧有没有 ffmpeg。
    void setFfmpegLocation(const QString &path);

private:
    // 建好进程、填上程序与参数，但不 start()：调用方连完信号再启动，
    // 因为 FailedToStart 可能是同步发出的，先启动后连接就会漏掉它。
    QProcess *prepareProcess(const QStringList &arguments);

    QString m_executablePath;
    QString m_ffmpegLocation;
    QString m_stagingDirectory;
};

} // namespace octograb
