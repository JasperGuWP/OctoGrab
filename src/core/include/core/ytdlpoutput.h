#pragma once

#include <optional>

#include <QByteArray>
#include <QList>
#include <QStringList>
#include <QStringView>
#include <QUrl>

#include <core/backendadapter.h>
#include <core/mediaentry.h>
#include <core/tier.h>

namespace octograb::ytdlp {

// yt-dlp 原始输出的解析与后端参数构造。全是纯函数：不起子进程、不碰文件系统，
// 因此适配器接缝测试可以直接喂 tests/fixtures/ytdlp/ 下录制的真实输出。

// --dump-json 的输出（一行一个 JSON 对象）→ 条目列表。解析不出的行跳过。
// 某个对象没报 webpage_url 时用 requestUrl 代替，保证条目一定带着能重新路由的 URL。
QList<MediaEntry> parseDumpJson(const QByteArray &output, const QUrl &requestUrl);

// 进度行 → 进度事件。以下都返回 nullopt：yt-dlp 自己打的行（[youtube] / [download] /
// [Merger] 等）、status 为 finished 的行（那是「当前这段格式下完了」，多格式合并时会在
// 中途出现，整条完成由 downloadCompleted 报）、以及 status 为 error 的行（失败路径属票 04）。
std::optional<DownloadProgress> parseProgressLine(QStringView line);

QStringList resolveArguments(const QUrl &url);

// 下载参数，档位到 yt-dlp 参数的翻译在这里。
// resultFilePath 是 yt-dlp 用 --print-to-file 写最终产物路径的地方——合并多格式时
// 产物名与扩展名都由 yt-dlp 决定，靠扫目录猜不可靠。
QStringList downloadArguments(const TierSelection &tier,
                              const QString &stagingDirectory,
                              const QString &resultFilePath,
                              const QUrl &url);

} // namespace octograb::ytdlp
