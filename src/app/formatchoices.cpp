#include "formatchoices.h"

#include <array>
#include <cstddef>

namespace octograb {

namespace {

struct ContainerChoice {
    QStringView label;
    ContainerFormat value;
};

struct CodecChoice {
    QStringView label;
    VideoCodec value;
};

// 顺序就是子菜单里的顺序（票 22 定案：封装 MP4/MKV，编码 跟随源/H.264/H.265）。
constexpr std::array kContainerChoices{
    ContainerChoice{u"保持原样", ContainerFormat::Keep},
    ContainerChoice{u"MP4", ContainerFormat::Mp4},
    ContainerChoice{u"MKV", ContainerFormat::Mkv},
};

constexpr std::array kCodecChoices{
    CodecChoice{u"跟随源", VideoCodec::Source},
    CodecChoice{u"H.264", VideoCodec::H264},
    CodecChoice{u"H.265", VideoCodec::H265},
};

struct AudioChoice {
    QStringView label;
    AudioFormat value;
};

// 顺序就是音频菜单里的顺序（v0.3 票 06 定案 1：保持原样 / MP3 / M4A / OGG）。
constexpr std::array kAudioChoices{
    AudioChoice{u"保持原样", AudioFormat::Keep},
    AudioChoice{u"MP3", AudioFormat::Mp3},
    AudioChoice{u"M4A", AudioFormat::M4a},
    AudioChoice{u"OGG", AudioFormat::Ogg},
};

template <typename Choices>
QStringList labelsOf(const Choices &choices)
{
    QStringList labels;
    labels.reserve(static_cast<qsizetype>(choices.size()));
    for (const auto &choice : choices)
        labels.append(choice.label.toString());
    return labels;
}

template <typename Choices, typename Value>
int indexOf(const Choices &choices, Value value)
{
    for (std::size_t index = 0; index < choices.size(); ++index) {
        if (choices[index].value == value)
            return static_cast<int>(index);
    }
    return -1;
}

} // namespace

QStringList containerFormatLabels()
{
    return labelsOf(kContainerChoices);
}

QStringList videoCodecLabels()
{
    return labelsOf(kCodecChoices);
}

std::optional<ContainerFormat> containerFormatAt(int index)
{
    const auto position = static_cast<std::size_t>(index);
    if (index < 0 || position >= kContainerChoices.size())
        return std::nullopt;
    return kContainerChoices[position].value;
}

std::optional<VideoCodec> videoCodecAt(int index)
{
    const auto position = static_cast<std::size_t>(index);
    if (index < 0 || position >= kCodecChoices.size())
        return std::nullopt;
    return kCodecChoices[position].value;
}

int containerFormatIndexFor(ContainerFormat container)
{
    return indexOf(kContainerChoices, container);
}

int videoCodecIndexFor(VideoCodec codec)
{
    return indexOf(kCodecChoices, codec);
}

QString containerFormatLabel(ContainerFormat container)
{
    const int index = containerFormatIndexFor(container);
    return index < 0 ? QString()
                     : kContainerChoices[static_cast<std::size_t>(index)].label.toString();
}

QString formatSummary(const FormatSelection &format)
{
    return containerFormatLabel(format.container);
}

QStringList audioFormatLabels()
{
    return labelsOf(kAudioChoices);
}

std::optional<AudioFormat> audioFormatAt(int index)
{
    const auto position = static_cast<std::size_t>(index);
    if (index < 0 || position >= kAudioChoices.size())
        return std::nullopt;
    return kAudioChoices[position].value;
}

int audioFormatIndexFor(AudioFormat format)
{
    return indexOf(kAudioChoices, format);
}

QString audioFormatLabel(AudioFormat format)
{
    const int index = audioFormatIndexFor(format);
    return index < 0 ? QString() : kAudioChoices[static_cast<std::size_t>(index)].label.toString();
}

QString audioFormatSummary(AudioFormat format)
{
    return audioFormatLabel(format);
}

} // namespace octograb