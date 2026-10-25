#pragma once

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
// 反向的名字 → 枚举等票 03 要读回 sidecar 时再加。
QString backendName(BackendId id);

} // namespace octograb
