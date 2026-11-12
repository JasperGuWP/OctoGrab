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

QString videoCodecLabel(VideoCodec codec)
{
    const int index = videoCodecIndexFor(codec);
    return index < 0 ? QString() : kCodecChoices[static_cast<std::size_t>(index)].label.toString();
}

QString formatSummary(const FormatSelection &format)
{
    if (format.container == ContainerFormat::Keep)
        return containerFormatLabel(ContainerFormat::Keep);
    return containerFormatLabel(format.container) + QStringLiteral(" · ")
           + videoCodecLabel(format.codec);
}

} // namespace octograb