#include "tierchoices.h"

#include <array>
#include <cstddef>

namespace octograb {

namespace {

struct MediaTypeChoice {
    QStringView label;
    MediaType value;
};

struct QualityTierChoice {
    QStringView label;
    QualityTier value;
};

// 顺序就是下拉里的顺序，也就是 spec 写的「原始 / 最高可用 / 4K / 1080p / 720p」。
// 「4K」对着 Resolution2160：显示名是叫法，枚举是翻译时要拿去比的高度上限，配对写在同一行。
constexpr std::array kMediaTypeChoices{
    MediaTypeChoice{u"视频", MediaType::Video},
    MediaTypeChoice{u"音频", MediaType::Audio},
};

constexpr std::array kQualityTierChoices{
    QualityTierChoice{u"原始", QualityTier::Original},
    QualityTierChoice{u"最高可用", QualityTier::BestAvailable},
    QualityTierChoice{u"4K", QualityTier::Resolution2160},
    QualityTierChoice{u"1080p", QualityTier::Resolution1080},
    QualityTierChoice{u"720p", QualityTier::Resolution720},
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

QStringList mediaTypeLabels()
{
    return labelsOf(kMediaTypeChoices);
}

QStringList qualityTierLabels()
{
    return labelsOf(kQualityTierChoices);
}

int defaultMediaTypeIndex()
{
    return indexOf(kMediaTypeChoices, TierSelection{}.mediaType);
}

int defaultQualityTierIndex()
{
    return indexOf(kQualityTierChoices, TierSelection{}.quality);
}

std::optional<TierSelection> tierSelection(int mediaTypeIndex, int qualityTierIndex)
{
    const auto mediaType = static_cast<std::size_t>(mediaTypeIndex);
    const auto quality = static_cast<std::size_t>(qualityTierIndex);
    if (mediaTypeIndex < 0 || qualityTierIndex < 0 || mediaType >= kMediaTypeChoices.size()
        || quality >= kQualityTierChoices.size())
        return std::nullopt;

    return TierSelection{kMediaTypeChoices[mediaType].value, kQualityTierChoices[quality].value};
}

} // namespace octograb
