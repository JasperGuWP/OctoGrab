#pragma once

#include <optional>
#include <utility>

#include <QString>

namespace octograb {

// 类型：档位的一半，也用来记录条目本身是视频还是音频。
enum class MediaType {
    Video,
    Audio,
};

// sidecar 里持久化的是名字而不是枚举下标：下标一改顺序，已入库的 sidecar 就全部读错。
inline QString mediaTypeName(MediaType mediaType)
{
    switch (mediaType) {
    case MediaType::Video:
        return QStringLiteral("video");
    case MediaType::Audio:
        return QStringLiteral("audio");
    }
    return {};
}

// 名字 → 枚举，读回 sidecar 时用。认不出的名字返回 std::nullopt：类型是分类 tabs 的依据，
// 猜错会把音频列进视频里，所以宁可这条不索引。
inline std::optional<MediaType> mediaTypeForName(const QString &name)
{
    if (name == mediaTypeName(MediaType::Video))
        return MediaType::Video;
    if (name == mediaTypeName(MediaType::Audio))
        return MediaType::Audio;
    return std::nullopt;
}

// 画质档。名字直接写分辨率数字，不写 4K / Full HD 这类营销叫法：
// 翻译时要拿去和后端的高度上限比，叫 Resolution2160 就不会有人猜它是 3840 还是 2160。
enum class QualityTier {
    Original,
    BestAvailable,
    Resolution2160,
    Resolution1080,
    Resolution720,
};

// 持久化用的名字（设置里的「默认档位」）。与 mediaTypeName 同一个理由：存名字不存下标，
// 枚举一改顺序，已存的偏好不会指错档。
inline QString qualityTierName(QualityTier quality)
{
    switch (quality) {
    case QualityTier::Original:
        return QStringLiteral("original");
    case QualityTier::BestAvailable:
        return QStringLiteral("best");
    case QualityTier::Resolution2160:
        return QStringLiteral("2160p");
    case QualityTier::Resolution1080:
        return QStringLiteral("1080p");
    case QualityTier::Resolution720:
        return QStringLiteral("720p");
    }
    return {};
}

// 认不出的名字返回 std::nullopt：存进来的字符串是唯一输入，猜一个档位比留在内置默认上更糟。
inline std::optional<QualityTier> qualityTierForName(const QString &name)
{
    for (const QualityTier quality : {QualityTier::Original,
                                      QualityTier::BestAvailable,
                                      QualityTier::Resolution2160,
                                      QualityTier::Resolution1080,
                                      QualityTier::Resolution720}) {
        if (qualityTierName(quality) == name)
            return quality;
    }
    return std::nullopt;
}

// 档位：用户选择的质量与类型的语义级别。翻译为后端参数发生在适配器内部，
// 某一档能不能选随路由到的后端变化，见下面的 TierSupport。
struct TierSelection {
    MediaType mediaType = MediaType::Video;
    QualityTier quality = QualityTier::BestAvailable;

    friend bool operator==(const TierSelection &, const TierSelection &) = default;
};

// 某一档在某一条条目上对应的真实下载格式候选（v0.3 票 04）。解析时从 yt-dlp 的 formats
// 数组算出：显示「编码 · 帧率 · 预估大小」用它，单条批下载钉死 format_id 也用它——
// 显示与下载按构造一致。sizeBytes 为 0 = 连估算都凑不出，界面整段省略。
struct TierFormatCandidate {
    QString videoFormatId;
    // 空 = 候选本身是合流格式（音视频同流），钉死时不拼 +audio。
    QString audioFormatId;
    int height = 0;
    // 整数帧（上游浮点四舍五入）；0 = 没报。
    int fps = 0;
    // 原始 vcodec 串；友好名（AV01 / VP9 / H.264…）是界面词汇，在 app 层翻译。
    QString vcodec;
    qint64 sizeBytes = 0;
    // 真 = 大小含 tbr×时长 估算成分（界面带「约」）；false = 全部实报。
    bool sizeEstimated = false;
};

// 某一档在某个后端上能不能选，不能选时为什么（spec 档位节：不可用档位灰掉并说明原因）。
//
// reason 是界面直接显示的短语，不是失败原因那种两句话：它出现在下拉里灰掉的那一项后面
//（ui.md 的 fg.disabled 那一档用色），也拼进「选择被可用性改掉」时的那一句内联提示。
// 所以它要短、要自己说得通（带上"抖音"这样的主语），并且不带句末的句号——拼接方决定标点。
// supported 为真时 reason 一律为空：支持这一侧没有文案要写。
struct TierSupport {
    bool supported = true;
    QString reason;

    static TierSupport unsupported(QString reason)
    {
        return TierSupport{false, std::move(reason)};
    }

    friend bool operator==(const TierSupport &, const TierSupport &) = default;
};

} // namespace octograb
