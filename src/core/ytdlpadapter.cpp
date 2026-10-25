#include <core/ytdlpadapter.h>

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include <core/ytdlpoutput.h>

namespace octograb {

namespace {

// accepts() 现在只认 YouTube，YouTube 的产物不带水印。
// 票 04 把这个适配器放宽成覆盖上千个平台的通用后端时，这里必须改成按平台判断：
// 同一个 yt-dlp 下到的抖音内容是带水印的。
constexpr bool kWatermarkFree = true;

const QString kResultFileSuffix = QStringLiteral(".octograb-result");

bool isYouTubeHost(const QString &host)
{
    // 认后缀而不是包含：notyoutube.com 不该被认进来。
    return host == QLatin1StringView{"youtu.be"} || host == QLatin1StringView{"youtube.com"}
           || host.endsWith(QLatin1StringView{".youtube.com"})
           || host == QLatin1StringView{"youtube-nocookie.com"}
           || host.endsWith(QLatin1StringView{".youtube-nocookie.com"});
}

bool succeeded(int exitCode, QProcess::ExitStatus exitStatus)
{
    return exitCode == 0 && exitStatus == QProcess::NormalExit;
}

// 进程起不来（可执行文件路径没配、被杀软拦了）在界面上要到票 04 才有可读的失败原因，
// 但至少在日志里留一条，否则人工验收时只看得见「什么都没发生」。
void warnOnStartFailure(QProcess *process)
{
    QObject::connect(process,
                     &QProcess::errorOccurred,
                     process,
                     [process](QProcess::ProcessError error) {
                         if (error == QProcess::FailedToStart)
                             qWarning() << "yt-dlp 起不来:" << process->program()
                                        << process->errorString();
                     });
}

} // namespace

YtDlpAdapter::YtDlpAdapter(QString executablePath, QString stagingDirectory, QObject *parent)
    : BackendAdapter(parent),
      m_executablePath(std::move(executablePath)),
      m_stagingDirectory(std::move(stagingDirectory))
{
}

BackendId YtDlpAdapter::id() const
{
    return BackendId::YtDlp;
}

bool YtDlpAdapter::accepts(const QUrl &url) const
{
    return isYouTubeHost(url.host().toLower());
}

QProcess *YtDlpAdapter::prepareProcess(const QStringList &arguments)
{
    auto *process = new QProcess(this);
    process->setProgram(m_executablePath);
    process->setArguments(arguments);
    warnOnStartFailure(process);
    return process;
}

void YtDlpAdapter::resolve(const QUrl &url)
{
    QProcess *process = prepareProcess(ytdlp::resolveArguments(url));

    // 解析结果要回带请求 URL：真实子进程是异步的，迟到的结果不能覆盖更新的一次请求。
    connect(process,
            &QProcess::finished,
            this,
            [this, url, process](int exitCode, QProcess::ExitStatus exitStatus) {
                const QByteArray output = process->readAllStandardOutput();
                process->deleteLater();
                // 失败路径（可读原因与一键重试）属票 04。
                if (!succeeded(exitCode, exitStatus))
                    return;
                emit resolved(url, ytdlp::parseDumpJson(output, url));
            });

    process->start();
}

void YtDlpAdapter::download(const MediaEntry &entry, const TierSelection &tier)
{
    QDir staging(m_stagingDirectory);
    if (!staging.mkpath(QStringLiteral(".")))
        return;

    // 合并多格式时产物名与扩展名都由 yt-dlp 决定，所以让它自己把最终路径写进这个文件。
    const QString resultFilePath = staging.absoluteFilePath(entry.contentId + kResultFileSuffix);
    // 上一次失败留下的结果文件会让这一次读到旧路径。
    QFile::remove(resultFilePath);

    QProcess *process = prepareProcess(
        ytdlp::downloadArguments(tier, m_stagingDirectory, resultFilePath, entry.sourceUrl));

    // --newline 保证一行一条进度，所以能按行读；半行留在 QIODevice 的行缓冲里等下一次。
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        while (process->canReadLine()) {
            const auto progress = ytdlp::parseProgressLine(QString::fromUtf8(process->readLine()));
            if (progress.has_value())
                emit downloadProgressed(*progress);
        }
    });

    connect(process,
            &QProcess::finished,
            this,
            [this, entry, resultFilePath, process](int exitCode, QProcess::ExitStatus exitStatus) {
                process->deleteLater();
                if (!succeeded(exitCode, exitStatus))
                    return;

                QFile result(resultFilePath);
                if (!result.open(QIODevice::ReadOnly))
                    return;
                const QString stagedFilePath = QString::fromUtf8(result.readAll()).trimmed();
                result.close();
                QFile::remove(resultFilePath);

                if (stagedFilePath.isEmpty() || !QFileInfo::exists(stagedFilePath))
                    return;

                emit downloadCompleted(DownloadOutcome{
                    entry.platform,
                    entry.contentId,
                    stagedFilePath,
                    Provenance{BackendId::YtDlp, kWatermarkFree},
                });
            });

    process->start();
}

} // namespace octograb
