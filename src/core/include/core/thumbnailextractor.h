#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <core/mediaentry.h>

class QProcess;
class QTimer;

namespace octograb {

// 首帧图抽帧器（票 20，ADR-0012）：后端没报缩略图的库条目，用托管 ffmpeg 抽字面第 0 帧、
// 缩到宽 320px 等比 JPEG，落在与媒体文件同主名的 .jpg 上（libraryThumbnailPath）。
//
// 串行队列（一次一个 ffmpeg 进程）、异步不阻塞 UI、单条 30 秒超时、失败静默跳过。
// ffmpeg 缺失（空路径）时整体缺席：不触发供给、不用 PATH 上用户自备的副本——
// 托管副本在就用、不在就算没有，行为可预测；ffmpeg 到位后下一轮补齐自然自愈。
// 这一层只依赖 QtCore，无 GUI 的测试能直接跑。
class ThumbnailExtractor : public QObject
{
    Q_OBJECT
public:
    explicit ThumbnailExtractor(QObject *parent = nullptr);
    // 退出杀干净子进程、队列直接丢弃。
    ~ThumbnailExtractor() override;

    // 这一条要不要抽首帧：视频 + 已入库 + 本地还没有图。音频跳过。
    // 票 21（ADR-0013）起不再看有没有远端：封面优先、首帧只补缺，有远端但封面抓失败的行也抽。
    static bool needsFirstFrame(const MediaEntry &entry);
    // 一条命令连抽带缩。纯函数，测试不起进程也能断言命令形状。
    static QStringList ffmpegArguments(const QString &mediaPath, const QString &thumbnailPath);

    // 托管 ffmpeg 的可执行文件路径；空串 = 缺失，所有抽帧静默跳过。
    // 路径真变了返回 true（调用方据此决定要不要跑一轮补齐），状态只活在这一层。
    bool setFfmpegPath(const QString &path);

    // 入队一条 / 一批。单条插队首（刚入库的是全库最新的一条）；一批照递进来的顺序
    // 接队尾（库索引顺序就是最近入库在前）。不满足 needsFirstFrame 的、已在队列或
    // 正在抽的静默丢弃；ffmpeg 缺失时什么都不收。
    void enqueue(const MediaEntry &entry);
    void enqueueAll(const QList<MediaEntry> &entries);
    // 丢弃队列、杀掉在飞的进程（换库目录时旧队列说的已经是上一个库）。
    void clear();

signals:
    // 一张首帧图真的落盘了才发；失败与超时静默（没产出文件就下次启动再试）。
    void thumbnailReady(const QString &libraryPath, const QString &thumbnailPath);

private:
    bool accept(const MediaEntry &entry) const;
    void pump();
    void finishCurrent(bool succeeded);

    QString m_ffmpegPath;
    QList<QString> m_queue;
    QProcess *m_process;
    QTimer *m_timeout;
    QString m_currentLibraryPath;
    QString m_currentThumbnailPath;
};

} // namespace octograb