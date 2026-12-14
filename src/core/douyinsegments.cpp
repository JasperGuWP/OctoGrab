#include <core/douyinadapter.h>
#include <core/douyinoutput.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <memory>

namespace octograb {

void DouyinAdapter::setSegmentFallback(bool enabled, const QString &ffmpegPath)
{
    m_segmentFallback = enabled;
    m_segmentFfmpeg = ffmpegPath;
}

void DouyinAdapter::downloadSegments(const MediaEntry &entry, const QString &videoId,
                                     const QString &python, const QString &ffmpeg,
                                     const QString &runDirectory)
{
    const auto fail = [this, entry](const QString &message) {
        emit downloadFailed({entry.platform, entry.contentId, message});
    };
    const QString executable = ffmpeg.isEmpty()
                                   ? QStandardPaths::findExecutable(QStringLiteral("ffmpeg"))
                                   : ffmpeg;
    if (!QFileInfo(executable).isFile()) {
        fail(QStringLiteral("分段合并需要 FFmpeg。请在设置里安装 FFmpeg 后重试。"));
        return;
    }
    QFile script(QStringLiteral(":/octograb/douyin_segments.py"));
    if (!script.open(QIODevice::ReadOnly)) {
        fail(QStringLiteral("无法读取分段下载组件。请重新安装 OctoGrab。"));
        return;
    }

    // 每次尝试独立存放，任何失败都不把半成品交给媒体库。
    auto work = std::make_shared<QTemporaryDir>(QDir(runDirectory).filePath("segments-XXXXXX"));
    if (!work->isValid()) {
        fail(QStringLiteral("无法创建分段临时目录。请检查磁盘空间和权限。"));
        return;
    }
    auto *process = new QProcess(this);
    process->setWorkingDirectory(work->path());
    process->setStandardErrorFile(QProcess::nullDevice());
    auto *timeout = new QTimer(process);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, process, &QProcess::kill);
    auto error = std::make_shared<QString>();
    const auto consume = [this, process, entry, error] {
        while (process->canReadLine()) {
            const auto data = QJsonDocument::fromJson(process->readLine()).object();
            if (data.contains("error"))
                *error = data.value("error").toString();
            const qint64 done = data.value("done").toInteger();
            const qint64 total = data.value("total").toInteger();
            if (total > 0 && done >= 0 && done <= total)
                emit downloadProgressed({entry.platform, entry.contentId, done, total});
        }
    };
    connect(process, &QProcess::readyReadStandardOutput, this, consume);
    connect(process, &QProcess::errorOccurred, this, [process, fail](QProcess::ProcessError code) {
        if (code == QProcess::FailedToStart) {
            process->deleteLater();
            fail(QStringLiteral("分段助手无法启动。请检查抖音后端的 Python 环境。"));
        }
    });
    connect(process, &QProcess::finished, this,
            [=, this](int code, QProcess::ExitStatus status) {
        const bool expired = !timeout->isActive();
        timeout->stop();
        consume();
        process->deleteLater();
        if (expired) {
            fail(QStringLiteral("分段下载超时。请重试。"));
            return;
        }
        if (status != QProcess::NormalExit || code != 0) {
            fail(error->isEmpty() ? QStringLiteral("分段下载异常退出。请检查后端环境。") : *error);
            return;
        }
        const QDir dir(work->path());
        QFile result(dir.filePath("result.json"));
        QJsonObject data;
        if (result.open(QIODevice::ReadOnly))
            data = QJsonDocument::fromJson(result.readAll()).object();
        const auto meta = douyin::productMeta(data, QString());
        const QFileInfo file(dir.filePath("merged.mp4"));
        const QString target = QDir(runDirectory).filePath(videoId + QStringLiteral(".mp4"));
        if (meta.contentId != videoId || !file.isFile() || file.isSymLink() || !file.size()
            || !QFile::rename(file.filePath(), target)) {
            fail(QStringLiteral("分段合并结果不完整或无法保存。请检查磁盘空间后重试。"));
            return;
        }
        MediaEntry product = entry;
        product.sizeBytes = QFileInfo(target).size();
        product.contentId = videoId;
        product.title = meta.title.isEmpty() ? videoId : meta.title;
        product.author = meta.author;
        product.uploadDate = meta.uploadDate;
        if (data.value("duration").toInteger() > 0)
            product.durationSeconds = data.value("duration").toInteger();
        if (data.value("height").toInt() > 0)
            product.resolutionHeight = data.value("height").toInt();
        if (data.value("fps").toInt() > 0)
            product.fps = data.value("fps").toInt();
        // 播放轨保留原标识，不作无水印承诺。
        emit downloadCompleted({entry.platform, entry.contentId, {{product, target}},
                                {id(), false}, {}});
    });

    timeout->start(60 * 60 * 1000);
    process->start(python, {"-I", "-X", "utf8", "-u", "-", videoId, executable});
    process->write(script.readAll());
    process->closeWriteChannel();
}

} // namespace octograb
