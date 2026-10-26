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
    }
    return {};
}

std::optional<BackendId> backendIdForName(const QString &name)
{
    // 一律拿 backendName 比，不另抄一份字面量：名字只有一处定义，两边不可能跑偏。
    for (const BackendId id : {BackendId::YtDlp,
                               BackendId::DouyinDownloader,
                               BackendId::WxChannelsDownload}) {
        if (backendName(id) == name)
            return id;
    }
    return std::nullopt;
}

} // namespace octograb
