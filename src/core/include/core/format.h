#pragma once

#include <optional>

#include <QString>

namespace octograb {

// 封装格式（票 22，ADR-0014）。Keep = 保持原样：不转封装也不转码，现有行为一字不变。
// 只做 MP4/MKV：MOV 与 MP4 同质，WebM 强制 VP9/AV1+Opus 组合会引入兼容性灰掉矩阵。
enum class ContainerFormat {
    Keep,
    Mp4,
    Mkv,
};

// 视频编码。Source = 跟随源：只转封装不转码（流复制）。
// 不做 AV1 编码：比 x265 还慢一个量级；源是 AV1 时跟随源照样能流复制进 MP4/MKV。
enum class VideoCodec {
    Source,
    H264,
    H265,
};

// 名字持久化（照 tier.h 先例）：存名字不存下标，枚举一改顺序已存的偏好不会指错。
inline QString containerFormatName(ContainerFormat container)
{
    switch (container) {
    case ContainerFormat::Keep:
        return QStringLiteral("keep");
    case ContainerFormat::Mp4:
        return QStringLiteral("mp4");
    case ContainerFormat::Mkv:
        return QStringLiteral("mkv");
    }
    return {};
}

inline std::optional<ContainerFormat> containerFormatForName(const QString &name)
{
    for (const ContainerFormat container :
         {ContainerFormat::Keep, ContainerFormat::Mp4, ContainerFormat::Mkv}) {
        if (containerFormatName(container) == name)
            return container;
    }
    return std::nullopt;
}

inline QString videoCodecName(VideoCodec codec)
{
    switch (codec) {
    case VideoCodec::Source:
        return QStringLiteral("source");
    case VideoCodec::H264:
        return QStringLiteral("h264");
    case VideoCodec::H265:
        return QStringLiteral("h265");
    }
    return {};
}

inline std::optional<VideoCodec> videoCodecForName(const QString &name)
{
    for (const VideoCodec codec : {VideoCodec::Source, VideoCodec::H264, VideoCodec::H265}) {
        if (videoCodecName(codec) == name)
            return codec;
    }
    return std::nullopt;
}

// 格式选择：封装与编码两维。默认保持原样 + 跟随源 = 什么都不做。
// 与档位正交：档位管取哪条源流，格式管取回来转成什么（ADR-0014）。
struct FormatSelection {
    ContainerFormat container = ContainerFormat::Keep;
    VideoCodec codec = VideoCodec::Source;

    friend bool operator==(const FormatSelection &, const FormatSelection &) = default;
};

// 要不要转换：只有选了目标封装才转。编码单独选（容器仍是 Keep）没有意义，
// 界面上容器=保持原样时编码子菜单灰掉，这里同样以容器为准。
inline bool convertsAnything(const FormatSelection &format)
{
    return format.container != ContainerFormat::Keep;
}

// 目标封装的文件扩展名（ingest 按临时文件扩展名搬进库，转换产物必须带对扩展名）。
inline QString containerSuffix(ContainerFormat container)
{
    switch (container) {
    case ContainerFormat::Mp4:
        return QStringLiteral("mp4");
    case ContainerFormat::Mkv:
        return QStringLiteral("mkv");
    case ContainerFormat::Keep:
        break;
    }
    return {};
}

// 容器收不收得下 srt 字幕轨（v0.3 票 05）：MP4 转 mov_text、MKV 流复制，其余收不下。
// 嵌入判定（服务层）只此一份——收不下时静默缺席，能力缺席不是失败。
inline bool containerAcceptsSrt(ContainerFormat container)
{
    return container == ContainerFormat::Mp4 || container == ContainerFormat::Mkv;
}

// 目标编码在 ffprobe 里的名字：H.265 的探针名是 hevc，不是 h265。
inline QString codecProbeName(VideoCodec codec)
{
    switch (codec) {
    case VideoCodec::H264:
        return QStringLiteral("h264");
    case VideoCodec::H265:
        return QStringLiteral("hevc");
    case VideoCodec::Source:
        break;
    }
    return {};
}

// 音频输出格式（v0.3 票 06）。Keep = 保持原样：源封装原样入库，与现状行为零变化。
// 只做 MP3/M4A/OGG 三选（对齐 4KVD+ 的 Extract Audio）；OGG 装 Vorbis（定案 5）。
enum class AudioFormat {
    Keep,
    Mp3,
    M4a,
    Ogg,
};

inline QString audioFormatName(AudioFormat format)
{
    switch (format) {
    case AudioFormat::Keep:
        return QStringLiteral("keep");
    case AudioFormat::Mp3:
        return QStringLiteral("mp3");
    case AudioFormat::M4a:
        return QStringLiteral("m4a");
    case AudioFormat::Ogg:
        return QStringLiteral("ogg");
    }
    return {};
}

inline std::optional<AudioFormat> audioFormatForName(const QString &name)
{
    for (const AudioFormat format :
         {AudioFormat::Keep, AudioFormat::Mp3, AudioFormat::M4a, AudioFormat::Ogg}) {
        if (audioFormatName(format) == name)
            return format;
    }
    return std::nullopt;
}

// 目标音频封装的文件扩展名（转换产物必须带对扩展名，入库按它搬）。
inline QString audioFormatSuffix(AudioFormat format)
{
    switch (format) {
    case AudioFormat::Mp3:
        return QStringLiteral("mp3");
    case AudioFormat::M4a:
        return QStringLiteral("m4a");
    case AudioFormat::Ogg:
        return QStringLiteral("ogg");
    case AudioFormat::Keep:
        break;
    }
    return {};
}

// 目标音频编码在 ffprobe 里的名字：M4A 装 AAC、OGG 装 Vorbis（定案 5/6）。
inline QString audioCodecProbeName(AudioFormat format)
{
    switch (format) {
    case AudioFormat::Mp3:
        return QStringLiteral("mp3");
    case AudioFormat::M4a:
        return QStringLiteral("aac");
    case AudioFormat::Ogg:
        return QStringLiteral("vorbis");
    case AudioFormat::Keep:
        break;
    }
    return {};
}

} // namespace octograb