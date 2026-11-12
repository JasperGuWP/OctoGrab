#include <core/thumbnailextractor.h>

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>

#include <core/medialibrary.h>

namespace octograb {

namespace {

// 单条抽帧的超时。一条通常几十毫秒到一两秒，30 秒还没完多半是文件坏了或磁盘卡了，
// 杀掉跳下一条——装饰性兜底不值得让队列陪一条坏文件等下去。
constexpr int kTimeoutMs = 30000;

} // namespace

ThumbnailExtractor::ThumbnailExtractor(QObject *parent)
    : QObject(parent),
      m_process(new QProcess(this)),
      m_timeout(new QTimer(this))
{
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(kTimeoutMs);
    connect(m_timeout, &QTimer::timeout, this, [this] { m_process->kill(); });

    connect(m_process,
            &QProcess::finished,
            this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                const QFileInfo output(m_currentThumbnailPath);
                finishCurrent(exitStatus == QProcess::NormalExit && exitCode == 0
                              && output.exists() && output.size() > 0);
            });
    // FailedToStart 之后 finished 不会来，这里收尾；其余错误（崩溃等）由 finished 收。
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finishCurrent(false);
    });
}

ThumbnailExtractor::~ThumbnailExtractor()
{
    // 先丢队列再杀：waitForFinished 会送达 finished，收尾里的 pump 若看见队列还有货，
    // 就会在析构途中再起一个 ffmpeg——「退出杀干净、队列直接丢弃」不许这件事。
    m_queue.clear();
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
}

bool ThumbnailExtractor::needsFirstFrame(const MediaEntry &entry)
{
    // 票 21（ADR-0013）翻转：不再看有没有远端——有远端但封面抓失败的行也要首帧顶上。
    // 判据是「视频 + 已入库 + 本地缺图」；封面优先、首帧只补缺。
    return entry.mediaType == MediaType::Video && !entry.libraryPath.isEmpty()
           && entry.localThumbnailPath.isEmpty();
}

QStringList ThumbnailExtractor::ffmpegArguments(const QString &mediaPath,
                                                const QString &thumbnailPath)
{
    // 字面第 0 帧（-frames:v 1）、宽 320px 等比（-2 保证高是偶数）、JPEG 高质量档。
    // -nostdin 免得 ffmpeg 等交互输入；-y 覆盖上一次失败留下的半张图。
    return {QStringLiteral("-nostdin"),
            QStringLiteral("-loglevel"),
            QStringLiteral("error"),
            QStringLiteral("-y"),
            QStringLiteral("-i"),
            mediaPath,
            QStringLiteral("-frames:v"),
            QStringLiteral("1"),
            QStringLiteral("-vf"),
            QStringLiteral("scale=320:-2"),
            QStringLiteral("-q:v"),
            QStringLiteral("2"),
            thumbnailPath};
}

bool ThumbnailExtractor::setFfmpegPath(const QString &path)
{
    if (path == m_ffmpegPath)
        return false;
    m_ffmpegPath = path;
    if (path.isEmpty())
        clear();
    return true;
}

void ThumbnailExtractor::enqueue(const MediaEntry &entry)
{
    if (!accept(entry))
        return;
    // 插队首：刚入库的是全库最新的一条，队列顺序跟库索引一致（最近入库在前），
    // 不该排在启动补齐的存量积压后面。
    m_queue.prepend(entry.libraryPath);
    pump();
}

void ThumbnailExtractor::enqueueAll(const QList<MediaEntry> &entries)
{
    // 递进来的就是库索引顺序（最近入库在前），照序接在队尾。
    for (const MediaEntry &entry : entries) {
        if (accept(entry))
            m_queue.append(entry.libraryPath);
    }
    pump();
}

bool ThumbnailExtractor::accept(const MediaEntry &entry) const
{
    return !m_ffmpegPath.isEmpty() && needsFirstFrame(entry)
           && entry.libraryPath != m_currentLibraryPath && !m_queue.contains(entry.libraryPath);
}

void ThumbnailExtractor::clear()
{
    m_queue.clear();
    if (m_process->state() != QProcess::NotRunning)
        m_process->kill();
}

void ThumbnailExtractor::pump()
{
    if (m_ffmpegPath.isEmpty() || !m_currentLibraryPath.isEmpty() || m_queue.isEmpty())
        return;
    m_currentLibraryPath = m_queue.takeFirst();
    m_currentThumbnailPath = libraryThumbnailPath(m_currentLibraryPath);
    m_process->setProgram(m_ffmpegPath);
    m_process->setArguments(ffmpegArguments(m_currentLibraryPath, m_currentThumbnailPath));
    m_process->start();
    m_timeout->start();
}

void ThumbnailExtractor::finishCurrent(bool succeeded)
{
    if (m_currentLibraryPath.isEmpty())
        return;
    m_timeout->stop();
    if (succeeded) {
        emit thumbnailReady(m_currentLibraryPath, m_currentThumbnailPath);
    } else {
        // 失败 / 超时 / 被杀：半张图不留——留着会被 rebuild 当成一张有效的首帧图。
        QFile::remove(m_currentThumbnailPath);
    }
    m_currentLibraryPath.clear();
    m_currentThumbnailPath.clear();
    pump();
}

} // namespace octograb