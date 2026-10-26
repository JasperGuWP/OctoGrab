#pragma once

#include <optional>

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

// 档位：用户选择的质量与类型的语义级别。翻译为后端参数发生在适配器内部，
// 某档是否可用随路由到的后端变化，那是票 06 的事。
struct TierSelection {
    MediaType mediaType = MediaType::Video;
    QualityTier quality = QualityTier::BestAvailable;

    friend bool operator==(const TierSelection &, const TierSelection &) = default;
};

} // namespace octograb
