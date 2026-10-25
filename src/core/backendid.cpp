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

} // namespace octograb
