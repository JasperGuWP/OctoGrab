#pragma once

#include <optional>

#include <QString>

namespace octograb {

// 后端：被 OctoGrab 适配的上游下载项目。
enum class BackendId {
    YtDlp,
    DouyinDownloader,
    WxChannelsDownload,
};

// 后端名就是上游项目名。它是 sidecar 里出处的持久化形式，也是界面上徽章显示的名字，
// 因此不用枚举的整数下标——整数下标一改顺序，已入库的 sidecar 就全部读错。
QString backendName(BackendId id);

// 名字 → 枚举，读回 sidecar 时用。认不出的名字返回 std::nullopt：出处记的是「实际完成下载的
// 后端」，猜一个等于在界面上撒谎，所以宁可这条不索引。
std::optional<BackendId> backendIdForName(const QString &name);

} // namespace octograb
