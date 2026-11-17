#include <core/backendid.h>

namespace octograb {

QString backendName(BackendId id)
{
    switch (id) {
    case BackendId::YtDlp:
        return QStringLiteral("yt-dlp");
    case BackendId::DouyinDownloader:
        return QStringLiteral("douyin-downloader");
    case BackendId::WxChannelsDownload:
        return QStringLiteral("wx_channels_download");
    case BackendId::Dtk:
        return QStringLiteral("dtk");
    case BackendId::Ffmpeg:
        return QStringLiteral("ffmpeg");
    }
    return {};
}

std::optional<BackendId> backendIdForName(const QString &name)
{
    // 一律拿 backendName 比，不另抄一份字面量：名字只有一处定义，两边不可能跑偏。
    // 列表里只有真下载后端：ffmpeg 的名字能正着翻出来（托管目录靠它），但出处读回不认它——
    // 没有哪条产物的字节是 ffmpeg 取回来的，认了等于在 sidecar 里撒一个不存在的后端。
    for (const BackendId id : {BackendId::YtDlp,
                               BackendId::DouyinDownloader,
                               BackendId::WxChannelsDownload,
                               BackendId::Dtk}) {
        if (backendName(id) == name)
            return id;
    }
    return std::nullopt;
}

} // namespace octograb
