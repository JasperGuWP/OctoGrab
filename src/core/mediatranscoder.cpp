#include <core/mediatranscoder.h>

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

namespace octograb {

namespace {

QString ffprobePathFor(const QString &ffmpegPath)
{
    // Gyan essentials 构建的 zip 里 ffmpeg 与 ffprobe 同目录；托管副本只认这一份，
    // 不用 PATH 上用户自备的副本（与抽帧器同一个理由）。
    return QFileInfo(ffmpegPath).absolutePath() + QStringLiteral("/ffprobe.exe");
}

} // namespace

MediaTranscoder::MediaTranscoder(QObject *parent, int timeoutMs)
    : QObject(parent),
      m_process(new QProcess(this)),
      m_timeout(new QTimer(this))
{
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(timeoutMs);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        m_timedOut = true;
        m_process->kill();
    });

    connect(m_process,
            &QProcess::finished,
            this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                if (!m_jobActive)
                    return;
                if (m_timedOut) {
                    finishJob(false);
                    return;
                }
                const bool ok = exitStatus == QProcess::NormalExit && exitCode == 0;
                if (m_probing) {
                    m_probing = false;
                    const QString fileSuffix = QFileInfo(m_current.inputPath).suffix().toLower();
                    if (ok) {
                        const ProbeInfo info = parseProbe(m_probeOutput);
                        m_durationSeconds = info.durationSeconds;
                        startAfterProbe(info.videoCodec,
                                        info.audioCodec,
                                        info.containerSuffix.isEmpty() ? fileSuffix
                                                                       : info.containerSuffix,
                                        true);
                    } else {
                        // 探针失败（ffprobe 缺失、文件读不了）按转码处理：转码对任何源都成立，
                        // 转封装却可能把不兼容的流塞进目标容器。源编码空串在 modeFor 里不匹配
                        // 任何目标编码，自然落到转码（跟随源除外——那本来就只转封装）。
                        startAfterProbe(QString(), QString(), fileSuffix, false);
                    }
                } else {
                    const QFileInfo output(m_outputPath);
                    finishJob(ok && output.exists() && output.size() > 0);
                }
            });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_jobActive)
            return;
        if (m_probing) {
            // ffprobe 起不来：保守路，直接转码（探针输出为空 → modeFor 落转码）。
            m_probing = false;
            startAfterProbe(QString(),
                            QString(),
                            QFileInfo(m_current.inputPath).suffix().toLower(),
                            false);
        } else {
            finishJob(false);
        }
    });
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        if (m_probing) {
            m_probeOutput += m_process->readAllStandardOutput();
            return;
        }
        m_progressBuffer += m_process->readAllStandardOutput();
        // -progress 的输出以 "progress=continue/end" 行收块；一块里带 out_time_us。
        while (true) {
            const int marker = m_progressBuffer.indexOf("progress=");
            if (marker < 0)
                break;
            const int eol = m_progressBuffer.indexOf('\n', marker);
            if (eol < 0)
                break;
            const QByteArray block = m_progressBuffer.left(eol);
            m_progressBuffer.remove(0, eol + 1);
            const qint64 us = parseProgressUs(block);
            if (us >= 0 && m_durationSeconds > 0.0) {
                const int percent =
                    qBound(0, static_cast<int>(us / (m_durationSeconds * 1000000.0) * 100), 99);
                emit progressed(m_current.platform, m_current.contentId, percent);
            }
        }
    });
}

MediaTranscoder::~MediaTranscoder()
{
    // 先丢队列再杀（照抽帧器析构的教训）：waitForFinished 会送达 finished，
    // 收尾里的 pump 若看见队列还有货就会在析构途中再起一个 ffmpeg。
    m_queue.clear();
    m_jobActive = false;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
}

ConversionMode MediaTranscoder::modeFor(const QString &sourceCodec,
                                        const QString &inputSuffix,
                                        const FormatSelection &format)
{
    if (format.container == ContainerFormat::Keep)
        return ConversionMode::Untouched;
    const bool containerMatches = inputSuffix == containerSuffix(format.container);
    const bool codecMatches = format.codec == VideoCodec::Source
                              || sourceCodec == codecProbeName(format.codec);
    if (containerMatches && codecMatches)
        return ConversionMode::Untouched;
    if (codecMatches)
        return ConversionMode::Remux;
    return ConversionMode::Transcode;
}

QStringList MediaTranscoder::remuxArguments(const QString &inputPath, const QString &outputPath)
{
    return {QStringLiteral("-nostdin"),
            QStringLiteral("-loglevel"),
            QStringLiteral("error"),
            QStringLiteral("-y"),
            QStringLiteral("-progress"),
            QStringLiteral("pipe:1"),
            QStringLiteral("-i"),
            inputPath,
            QStringLiteral("-c"),
            QStringLiteral("copy"),
            outputPath};
}

QStringList MediaTranscoder::transcodeArguments(const QString &inputPath,
                                                const QString &outputPath,
                                                VideoCodec codec,
                                                bool copyAudio)
{
    QStringList args{QStringLiteral("-nostdin"),
                     QStringLiteral("-loglevel"),
                     QStringLiteral("error"),
                     QStringLiteral("-y"),
                     QStringLiteral("-progress"),
                     QStringLiteral("pipe:1"),
                     QStringLiteral("-i"),
                     inputPath,
                     QStringLiteral("-c:v"),
                     codec == VideoCodec::H265 ? QStringLiteral("libx265")
                                               : QStringLiteral("libx264"),
                     QStringLiteral("-crf"),
                     codec == VideoCodec::H265 ? QStringLiteral("23") : QStringLiteral("18"),
                     QStringLiteral("-preset"),
                     QStringLiteral("medium"),
                     QStringLiteral("-pix_fmt"),
                     QStringLiteral("yuv420p")};
    if (copyAudio) {
        args << QStringLiteral("-c:a") << QStringLiteral("copy");
    } else {
        args << QStringLiteral("-c:a") << QStringLiteral("aac") << QStringLiteral("-b:a")
             << QStringLiteral("192k");
    }
    args << outputPath;
    return args;
}

bool MediaTranscoder::audioCopyable(ContainerFormat container, const QString &audioCodec)
{
    if (audioCodec.isEmpty() || container == ContainerFormat::Mkv)
        return true;
    // MP4 只收常见几种；其余（vorbis、wmav2 等）转 AAC。opus/flac 进 MP4 是 ffmpeg
    // 近年支持的组合，列进来免得白转一道音频。
    static const QStringList kMp4Audio = {QStringLiteral("aac"),
                                          QStringLiteral("mp3"),
                                          QStringLiteral("ac3"),
                                          QStringLiteral("eac3"),
                                          QStringLiteral("opus"),
                                          QStringLiteral("flac"),
                                          QStringLiteral("alac")};
    return kMp4Audio.contains(audioCodec);
}

QStringList MediaTranscoder::probeArguments(const QString &inputPath)
{
    return {QStringLiteral("-v"),
            QStringLiteral("error"),
            QStringLiteral("-show_entries"),
            QStringLiteral("stream=codec_type,codec_name,disposition:format=duration,format_name"),
            QStringLiteral("-of"),
            QStringLiteral("json"),
            inputPath};
}

MediaTranscoder::ProbeInfo MediaTranscoder::parseProbe(const QByteArray &json)
{
    ProbeInfo info;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    for (const QJsonValue &value : root.value(QLatin1String("streams")).toArray()) {
        const QJsonObject stream = value.toObject();
        const QString type = stream.value(QLatin1String("codec_type")).toString();
        if (type == QLatin1String("video")) {
            // 内嵌封面也是一条 video 流（mjpeg/png），认了它源编码就判错。
            if (stream.value(QLatin1String("disposition")).toObject()
                    .value(QLatin1String("attached_pic")).toInt() == 1)
                continue;
            if (info.videoCodec.isEmpty())
                info.videoCodec = stream.value(QLatin1String("codec_name")).toString();
        } else if (type == QLatin1String("audio") && info.audioCodec.isEmpty()) {
            info.audioCodec = stream.value(QLatin1String("codec_name")).toString();
        }
    }
    const QJsonObject format = root.value(QLatin1String("format")).toObject();
    info.durationSeconds = format.value(QLatin1String("duration")).toString().toDouble();
    const QString formatName = format.value(QLatin1String("format_name")).toString().toLower();
    // ffprobe 的封装名与扩展名不是一套词：matroska 就是 mkv，mov 与 mp4 同质。
    // 其余名字原样返回（avi/webm…），与目标后缀比不上自然判不符。
    if (formatName == QLatin1String("matroska"))
        info.containerSuffix = QStringLiteral("mkv");
    else if (formatName == QLatin1String("mov") || formatName == QLatin1String("mp4")
             || formatName == QLatin1String("m4v"))
        info.containerSuffix = QStringLiteral("mp4");
    else
        info.containerSuffix = formatName;
    return info;
}

qint64 MediaTranscoder::parseProgressUs(const QByteArray &progressBlock)
{
    const int key = progressBlock.indexOf("out_time_us=");
    if (key < 0)
        return -1;
    const int start = key + QByteArrayLiteral("out_time_us=").size();
    int end = progressBlock.indexOf('\n', start);
    if (end < 0)
        end = progressBlock.size();
    bool ok = false;
    const qint64 us = progressBlock.mid(start, end - start).trimmed().toLongLong(&ok);
    return ok ? us : -1;
}

bool MediaTranscoder::setFfmpegPath(const QString &path)
{
    if (path == m_ffmpegPath)
        return false;
    m_ffmpegPath = path;
    if (path.isEmpty())
        cancelAll();
    return true;
}

bool MediaTranscoder::hasFfmpeg() const
{
    return !m_ffmpegPath.isEmpty();
}

void MediaTranscoder::enqueue(const ConversionJob &job)
{
    if (m_ffmpegPath.isEmpty())
        return;
    m_queue.append(job);
    pump();
}

void MediaTranscoder::cancelAll()
{
    // ffmpeg 没了：队列与在飞的任务都走失败路（原文件入库 + notice）。先摘账再杀进程，
    // 进程收尾的 finished 看见 m_jobActive 已假就不会再收一次尾。
    const QList<ConversionJob> queued = m_queue;
    m_queue.clear();
    const bool hadCurrent = m_jobActive;
    const ConversionJob current = m_current;
    m_jobActive = false;
    m_current = {};
    m_timeout->stop();
    if (m_process->state() != QProcess::NotRunning)
        m_process->kill();
    for (const ConversionJob &job : queued)
        emit finished(job.inputPath, job.inputPath, false);
    if (hadCurrent)
        emit finished(current.inputPath, current.inputPath, false);
}

void MediaTranscoder::pump()
{
    if (m_ffmpegPath.isEmpty() || m_jobActive || m_queue.isEmpty())
        return;
    m_current = m_queue.takeFirst();
    m_jobActive = true;
    m_probing = true;
    m_timedOut = false;
    m_probeOutput.clear();
    m_progressBuffer.clear();
    m_durationSeconds = 0.0;
    m_outputPath.clear();
    m_mode = ConversionMode::Untouched;
    startProbe();
    m_timeout->start();
}

void MediaTranscoder::startProbe()
{
    m_process->setProgram(ffprobePathFor(m_ffmpegPath));
    m_process->setArguments(probeArguments(m_current.inputPath));
    m_process->start();
}

void MediaTranscoder::startConvert()
{
    emit progressed(m_current.platform, m_current.contentId, -1);
    m_process->setProgram(m_ffmpegPath);
    m_process->setArguments(m_mode == ConversionMode::Remux
                                ? remuxArguments(m_current.inputPath, m_outputPath)
                                : transcodeArguments(m_current.inputPath,
                                                     m_outputPath,
                                                     m_current.format.codec,
                                                     m_copyAudio));
    m_process->start();
}

void MediaTranscoder::startAfterProbe(const QString &videoCodec,
                                      const QString &audioCodec,
                                      const QString &sourceSuffix,
                                      bool audioKnown)
{
    m_mode = modeFor(videoCodec, sourceSuffix, m_current.format);
    // 探针没探成时音频编码未知：-c:a copy 可能把装不进目标容器的流塞进去整条失败，
    // 保守转 AAC（探成了才按 audioCopyable 决定）。
    m_copyAudio = audioKnown && audioCopyable(m_current.format.container, audioCodec);
    if (m_mode == ConversionMode::Untouched) {
        finishJob(true);
        return;
    }
    m_outputPath = m_current.inputPath + QStringLiteral(".conv.")
                   + containerSuffix(m_current.format.container);
    startConvert();
}

void MediaTranscoder::finishJob(bool succeeded)
{
    if (!m_jobActive)
        return;
    m_timeout->stop();
    const ConversionJob job = m_current;
    const QString output = m_outputPath;
    const ConversionMode mode = m_mode;
    m_jobActive = false;
    m_current = {};
    m_outputPath.clear();
    if (succeeded && mode == ConversionMode::Untouched) {
        emit finished(job.inputPath, job.inputPath, true);
    } else if (succeeded) {
        // 转换成功：原产物删掉，临时区不留两份（产物已被转换产物取代）。
        QFile::remove(job.inputPath);
        emit finished(job.inputPath, output, true);
    } else {
        // 失败 / 超时 / 被杀：半成品不留，原文件还在，服务层拿它照常入库。
        if (!output.isEmpty())
            QFile::remove(output);
        emit finished(job.inputPath, job.inputPath, false);
    }
    pump();
}

} // namespace octograb