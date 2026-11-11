#pragma once

#include <algorithm>
#include <optional>
#include <utility>

#include <QList>

#include <core/backendid.h>
#include <core/mediaentry.h>

namespace octograb {

// 一次解析出来的条目，带上它接下来会怎么走。
//
// 路由信息是这一次解析的属性，不是条目的：同一条内容换一个后端下载，出处就跟着换，
// 所以它不进 MediaEntry、也不进 sidecar——库里记的永远是既成事实。
struct RoutedEntry {
    // 默认构造是给 QHash::value() 用的：它要能造一个「什么都没有」的值出来。
    RoutedEntry() = default;

    // routes 可以空：已入库的条目出处是既成事实，没有可选的后端了。
    RoutedEntry(MediaEntry entry, QList<Provenance> routes = {}, bool processed = false)
        : entry(std::move(entry)), routes(std::move(routes)), processed(processed)
    {
    }

    MediaEntry entry;

    // 这一条目能走的后端，第一个是路由表选定的默认（用户覆盖就是在界面上换选其中一项）。
    // 每项带着那个后端在这个平台上会报的出处，界面在还没下载时照它显示出处那一格；
    // 下载完成后的既成事实覆盖它。已入库的条目这里是空的：出处已经是事实，没有可选的了。
    QList<Provenance> routes;

    // 已处理：去重键（平台 + 内容 ID，CONTEXT.md）已经在媒体库里。
    // 批量解析时此类条目默认不勾选（spec 故事 9），所以重跑同一个合集不会重复下载。
    //
    // 它是服务层算出来的事实，不是界面自己比的：键的定义在核心（微信那条路的键是文件哈希），
    // 而「勾选状态」归界面那一层——与后端覆盖同一个分工（服务层持有事实、模型持有选择）。
    // 库里那条被删掉之后它要变回 false，所以每次库变动都重算。
    bool processed = false;

    // URL-only 载体行（票 17 的直投，票 18 给它定了住所）：承担解析的适配器声明自己的
    // resolve() 只合成载体行时由服务层打上。它是下载的替身、不是可挑选的解析结果，
    // 住主列表、不进解析窗（ADR-0011）。
    bool urlOnly = false;
};

// 一次下载请求：一条条目，加上用户为**这一条**换选过的后端（覆盖，CONTEXT.md）。
// backend 为空就按路由表走。
//
// 单条下载与批量下载共用这一个形状，于是两者的语义不会跑偏：批量不是「把覆盖丢掉、
// 全部按默认后端下」，用户在某一行的出处那一格换选过后端，勾选批量时那一条照样照他选的走。
struct DownloadRequest {
    DownloadRequest(MediaEntry entry, std::optional<BackendId> backend = std::nullopt)
        : entry(std::move(entry)), backend(backend)
    {
    }

    MediaEntry entry;
    std::optional<BackendId> backend;
};

// 单条链接一步下载的判定（票 16，ADR-0009）：解析结果恰好一条、且那一条不属于任何合集，
// 才算「单视频链接」，解析收尾即自动入队。
//
// 判定只能在解析之后：collection 由后端输出填，CONTEXT.md「合集」词条明文规定种类由后端输出
// 判定、不靠 URL 形状猜。所以这条规则自己就兜住了边界情况——只有一个视频的播放列表、只有一条
// 的频道，collection 有值，不算单视频，照旧两步。零条与多条也都不是。
inline bool isSingleVideoResolve(const QList<RoutedEntry> &entries)
{
    return entries.size() == 1 && !entries.first().entry.collection.has_value();
}

// 解析结果的住所判定（票 18，ADR-0011）：需要挑选的解析结果才开解析窗。
// 合集与多条永远开；单条看「解析后自动下载」开关——开着直达主列表排队态、不开窗，
// 关掉则一行也是批次（批次只住窗口）；直投的载体行永不进窗。零条也算开：
// 失败原因与「没解析出条目」的空态住窗口里，窗口留着等用户手动关。
inline bool resolveOpensWindow(const QList<RoutedEntry> &entries, bool autoDownload)
{
    if (std::ranges::any_of(entries, [](const RoutedEntry &entry) { return entry.urlOnly; }))
        return false;
    return !(autoDownload && isSingleVideoResolve(entries));
}

} // namespace octograb
