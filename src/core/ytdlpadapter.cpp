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

// finished 回调的起手式，两个动作共用：成败、失败描述，然后把进程所有权交还事件循环。
// 失败描述必须在 deleteLater 之前取：errorString 问的是还活着的进程。
struct FinishedReport {
    bool ok;
    QString failure;
};

FinishedReport takeFinished(QProcess *process, int exitCode, QProcess::ExitStatus exitStatus)
{
    const bool ok = succeeded(exitCode, exitStatus);
    const QString failure = ok ? QString() : process->errorString();
    process->deleteLater();
    return FinishedReport{ok, failure};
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
                const FinishedReport report = takeFinished(process, exitCode, exitStatus);
                if (!report.ok) {
                    qWarning() << "yt-dlp 解析失败:" << url.toString() << report.failure;
                    // 失败也要发 resolved 收尾（空列表）：不发，界面就永远停在「正在解析…」。
                    // 空结果不是失败原因，可读的失败原因与一键重试属票 04。
                    emit resolved(url, {});
                    return;
                }
                emit resolved(url, ytdlp::parseDumpJson(output, url));
            });

    // 进程起不来时 finished 不会发（只有 errorOccurred），同样要收尾。
    connect(process,
            &QProcess::errorOccurred,
            this,
            [this, url, process](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                process->deleteLater();
                emit resolved(url, {});
            });

    process->start();
}

void YtDlpAdapter::download(const MediaEntry &entry, const TierSelection &tier)
{
    QDir staging(m_stagingDirectory);
    if (!staging.mkpath(QStringLiteral("."))) {
        qWarning() << "临时区建不出来:" << m_stagingDirectory;
        return;
    }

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
                const FinishedReport report = takeFinished(process, exitCode, exitStatus);

                // 下载失败一条事件都不发：失败态、可读原因与一键重试属票 04。
                // 后果是界面上那一行会停在「下载中」，所以这里至少在日志里留下三条线索。
                if (!report.ok) {
                    qWarning() << "yt-dlp 下载失败:" << entry.sourceUrl.toString()
                               << report.failure;
                    return;
                }

                QFile result(resultFilePath);
                if (!result.open(QIODevice::ReadOnly)) {
                    qWarning() << "yt-dlp 没写出产物路径文件:" << resultFilePath;
                    return;
                }
                const QString stagedFilePath = QString::fromUtf8(result.readAll()).trimmed();
                result.close();
                QFile::remove(resultFilePath);

                if (stagedFilePath.isEmpty() || !QFileInfo::exists(stagedFilePath)) {
                    qWarning() << "yt-dlp 报的产物不在临时区里:" << stagedFilePath;
                    return;
                }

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
