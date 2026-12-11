#include <core/ytdlpadapter.h>

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include <core/platform.h>
#include <core/ytdlpoutput.h>

namespace octograb {

namespace {

// 失败原因一律是翻译过的两句话（ui.md：`<出了什么>。<你可以怎么办>`，禁止贴后端 stderr）。
// 后端自己说了什么进日志，不进界面——人工验收时看日志，用户看这一句。
// "要登录态"与"内容不可见"分开翻译在 ytdlpoutput 里，那里是纯函数、能拿真实 stderr 测。
const QString kReasonNotStarted =
    QStringLiteral("yt-dlp 没能启动。到设置里检查它的可执行文件路径。");
const QString kReasonProductMissing =
    QStringLiteral("没能从临时区取到 yt-dlp 的产物。再试一次。");

const QString kResultFileSuffix = QStringLiteral(".octograb-result");

bool succeeded(int exitCode, QProcess::ExitStatus exitStatus)
{
    return exitCode == 0 && exitStatus == QProcess::NormalExit;
}

// finished 回调的起手式，两个动作共用：成败、后端自己说的话，然后把进程所有权交还事件循环。
// stderr 必须在 deleteLater 之前读：读的是还活着的进程。
struct FinishedReport {
    bool ok;
    QString backendOutput;
};

FinishedReport takeFinished(QProcess *process, int exitCode, QProcess::ExitStatus exitStatus)
{
    const bool ok = succeeded(exitCode, exitStatus);
    const QString backendOutput = QString::fromUtf8(process->readAllStandardError()).trimmed();
    process->deleteLater();
    return FinishedReport{ok, backendOutput};
}

// 进程起不来（可执行文件路径没配、被杀软拦了）在界面上只有一句「没能启动」，
// 具体原因留一条日志，否则人工验收时只看得见「什么都没发生」。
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

YtDlpAdapter::YtDlpAdapter(QString executablePath,
                           QString ffmpegLocation,
                           QString stagingDirectory,
                           QObject *parent)
    : BackendAdapter(parent),
      m_executablePath(std::move(executablePath)),
      m_ffmpegLocation(std::move(ffmpegLocation)),
      m_stagingDirectory(std::move(stagingDirectory))
{
}

BackendId YtDlpAdapter::id() const
{
    return BackendId::YtDlp;
}

void YtDlpAdapter::setExecutablePath(const QString &executablePath)
{
    m_executablePath = executablePath;
}

const QString &YtDlpAdapter::executablePath() const
{
    return m_executablePath;
}

void YtDlpAdapter::setFfmpegLocation(const QString &path)
{
    m_ffmpegLocation = path;
}

void YtDlpAdapter::setProxyUrl(const QString &proxyUrl)
{
    m_proxyUrl = proxyUrl;
}

void YtDlpAdapter::setLimitRate(const QString &limitRate)
{
    m_limitRate = limitRate;
}

bool YtDlpAdapter::accepts(const QUrl &url) const
{
    // 通用后端：yt-dlp 支持上千个站点，逐个列 host 既列不全也维护不动。
    // 认不出来的链接一律接下来，让 yt-dlp 自己说「不支持」——它那句比我们猜准。
    const QString scheme = url.scheme().toLower();
    return (scheme == QLatin1StringView{"http"} || scheme == QLatin1StringView{"https"})
           && !url.host().isEmpty();
}

Provenance YtDlpAdapter::provenanceFor(const QString &platform) const{
    // 同一个后端在不同平台上产物不一样：抖音经 yt-dlp 下到的是带水印的那一版
    // （spec 的 Problem Statement 里，用户每次要权衡的就是这件事），已核实，所以按平台判。
    // 其余平台 yt-dlp 取的是源流，按无水印报——这个默认是乐观的：哪天核实出第二个
    // 带水印的平台，往这个判断里加一个名字，别让它悄悄继续报 true。
    return Provenance{BackendId::YtDlp, platform != platforms::kDouyin};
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
    QProcess *process = prepareProcess(ytdlp::resolveArguments(url, m_proxyUrl));

    // 解析结果要回带请求 URL：真实子进程是异步的，迟到的结果不能覆盖更新的一次请求。
    connect(process,
            &QProcess::finished,
            this,
            [this, url, process](int exitCode, QProcess::ExitStatus exitStatus) {
                const QByteArray output = process->readAllStandardOutput();
                const FinishedReport report = takeFinished(process, exitCode, exitStatus);
                const QList<MediaEntry> entries = ytdlp::parseDumpJson(output, url);
                // 合集里夹着一条取不到的内容（私密的、已删的）时 yt-dlp 会继续走完其余的、
                // 但退出码非 0。那时该报的是「解析出了这些条目」，不是「整批失败」：
                // 一条视频不该让一个频道批量下不了。一条都没解析出来才是真失败。
                if (!report.ok && entries.isEmpty()) {
                    qWarning() << "yt-dlp 解析失败:" << url.toString() << report.backendOutput;
                    emit resolveFailed(
                        ResolveFailure{url,
                                       ytdlp::resolveFailureReason(report.backendOutput,
                                                                   platformForUrl(url))});
                    return;
                }
                if (!report.ok)
                    qWarning() << "yt-dlp 解析部分失败（已按解析出的条目继续）:"
                               << url.toString() << report.backendOutput;
                emit resolved(url, entries);
            });

    // 进程起不来时 finished 不会发（只有 errorOccurred），同样要收尾，
    // 否则界面永远停在「正在解析…」。
    connect(process,
            &QProcess::errorOccurred,
            this,
            [this, url, process](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                process->deleteLater();
                emit resolveFailed(ResolveFailure{url, kReasonNotStarted});
            });

    process->start();
}

void YtDlpAdapter::download(const MediaEntry &entry, const TierSelection &tier)
{
    QDir staging(m_stagingDirectory);
    if (!staging.mkpath(QStringLiteral("."))) {
        qWarning() << "临时区建不出来:" << m_stagingDirectory;
        emit downloadFailed(DownloadFailure{entry.platform,
                                            entry.contentId,
                                            kReasonProductMissing});
        return;
    }

    // 合并多格式时产物名与扩展名都由 yt-dlp 决定，所以让它自己把最终路径写进这个文件。
    const QString resultFilePath = staging.absoluteFilePath(entry.contentId + kResultFileSuffix);
    // 上一次失败留下的结果文件会让这一次读到旧路径。
    QFile::remove(resultFilePath);

    QProcess *process = prepareProcess(
        ytdlp::downloadArguments(tier, m_stagingDirectory, resultFilePath, entry.sourceUrl,
                                 m_ffmpegLocation, ytdlp::pinnedFormatFor(entry, tier),
                                 entry.requestedSubtitles, m_proxyUrl, m_limitRate));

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

                if (!report.ok) {
                    qWarning() << "yt-dlp 下载失败:" << entry.sourceUrl.toString()
                               << report.backendOutput;
                    emit downloadFailed(
                        DownloadFailure{entry.platform,
                                        entry.contentId,
                                        ytdlp::downloadFailureReason(report.backendOutput,
                                                                     entry.platform)});
                    return;
                }

                QFile result(resultFilePath);
                if (!result.open(QIODevice::ReadOnly)) {
                    qWarning() << "yt-dlp 没写出产物路径文件:" << resultFilePath;
                    emit downloadFailed(
                        DownloadFailure{entry.platform, entry.contentId, kReasonProductMissing});
                    return;
                }
                const QString stagedFilePath = QString::fromUtf8(result.readAll()).trimmed();
                result.close();
                QFile::remove(resultFilePath);

                if (stagedFilePath.isEmpty() || !QFileInfo::exists(stagedFilePath)) {
                    qWarning() << "yt-dlp 报的产物不在临时区里:" << stagedFilePath;
                    emit downloadFailed(DownloadFailure{
                        entry.platform,
                        entry.contentId,
                        ytdlp::productMissingReason(report.backendOutput)});
                    return;
                }

                // 字幕附件（票 05）：命名约定 %(id)s.<lang>.srt，从临时区文件名里认。
                // 字幕下载失败 yt-dlp 只警告仍以 0 退出——认到几个算几个，静默不连坐视频。
                QStringList subtitleFiles;
                const QStringList stagedNames =
                    QDir(m_stagingDirectory).entryList(QDir::Files);
                for (const QString &name :
                     ytdlp::stagedSubtitleFiles(stagedNames, entry.contentId))
                    subtitleFiles.append(QDir(m_stagingDirectory).absoluteFilePath(name));

                emit downloadCompleted(DownloadOutcome{
                    entry.platform,
                    entry.contentId,
                    {DownloadArtifact{entry, stagedFilePath, subtitleFiles}},
                    provenanceFor(entry.platform),
                    QString(),
                });
            });

    connect(process,
            &QProcess::errorOccurred,
            this,
            [this, entry, process](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                process->deleteLater();
                emit downloadFailed(
                    DownloadFailure{entry.platform, entry.contentId, kReasonNotStarted});
            });

    process->start();
}

} // namespace octograb
