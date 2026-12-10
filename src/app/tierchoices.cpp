#include "tierchoices.h"

#include <array>
#include <cstddef>

#include <QHash>

#include "entrylistmodel.h"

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

std::optional<MediaType> mediaTypeAt(int mediaTypeIndex)
{
    const auto index = static_cast<std::size_t>(mediaTypeIndex);
    if (mediaTypeIndex < 0 || index >= kMediaTypeChoices.size())
        return std::nullopt;
    return kMediaTypeChoices[index].value;
}

std::optional<QualityTier> qualityTierAt(int qualityTierIndex)
{
    const auto index = static_cast<std::size_t>(qualityTierIndex);
    if (qualityTierIndex < 0 || index >= kQualityTierChoices.size())
        return std::nullopt;
    return kQualityTierChoices[index].value;
}

int mediaTypeIndexFor(MediaType mediaType)
{
    return indexOf(kMediaTypeChoices, mediaType);
}

int qualityTierIndexFor(QualityTier quality)
{
    return indexOf(kQualityTierChoices, quality);
}

QString mediaTypeLabel(MediaType mediaType)
{
    const int index = mediaTypeIndexFor(mediaType);
    return index < 0 ? QString() : kMediaTypeChoices[static_cast<std::size_t>(index)].label.toString();
}

QString qualityTierLabel(QualityTier quality)
{
    const int index = qualityTierIndexFor(quality);
    return index < 0 ? QString()
                     : kQualityTierChoices[static_cast<std::size_t>(index)].label.toString();
}

std::optional<TierSelection> tierSelection(int mediaTypeIndex, int qualityTierIndex)
{
    const auto mediaType = mediaTypeAt(mediaTypeIndex);
    const auto quality = qualityTierAt(qualityTierIndex);
    if (!mediaType || !quality)
        return std::nullopt;

    return TierSelection{*mediaType, *quality};
}

QString videoCodecLabel(const QString &vcodec)
{
    if (vcodec.isEmpty())
        return {};
    const QString family = vcodec.section(QLatin1Char('.'), 0, 0);
    if (family == QLatin1StringView{"av01"})
        return QStringLiteral("AV01");
    if (family == QLatin1StringView{"vp9"} || family == QLatin1StringView{"vp09"})
        return QStringLiteral("VP9");
    if (family == QLatin1StringView{"avc1"})
        return QStringLiteral("H.264");
    if (family == QLatin1StringView{"hev1"} || family == QLatin1StringView{"hvc1"})
        return QStringLiteral("H.265");
    return family;
}

QString tierFormatDetail(const TierFormatCandidate &candidate)
{
    QStringList segments;
    if (candidate.height > 0)
        segments << QStringLiteral("%1p").arg(candidate.height);
    const QString codec = videoCodecLabel(candidate.vcodec);
    if (!codec.isEmpty())
        segments << codec;
    if (candidate.fps > 0)
        segments << QStringLiteral("%1fps").arg(candidate.fps);
    if (candidate.sizeBytes > 0) {
        segments << (candidate.sizeEstimated ? QStringLiteral("约") : QString())
                        + formatBytes(candidate.sizeBytes);
    }
    return segments.join(QStringLiteral(" · "));
}

QString subtitleLanguageLabel(const QString &code)
{
    if (code.isEmpty())
        return {};
    static const QHash<QString, QString> kNames = {
        {QStringLiteral("en"), QStringLiteral("英语")},
        {QStringLiteral("zh"), QStringLiteral("中文")},
        {QStringLiteral("zh-CN"), QStringLiteral("简体中文")},
        {QStringLiteral("zh-TW"), QStringLiteral("繁体中文")},
        {QStringLiteral("zh-Hans"), QStringLiteral("简体中文")},
        {QStringLiteral("zh-Hant"), QStringLiteral("繁体中文")},
        {QStringLiteral("ja"), QStringLiteral("日语")},
        {QStringLiteral("ko"), QStringLiteral("韩语")},
        {QStringLiteral("fr"), QStringLiteral("法语")},
        {QStringLiteral("fr-CA"), QStringLiteral("法语（加拿大）")},
        {QStringLiteral("de"), QStringLiteral("德语")},
        {QStringLiteral("es"), QStringLiteral("西班牙语")},
        {QStringLiteral("ru"), QStringLiteral("俄语")},
        {QStringLiteral("pt"), QStringLiteral("葡萄牙语")},
        {QStringLiteral("pt-BR"), QStringLiteral("葡萄牙语（巴西）")},
        {QStringLiteral("pt-PT"), QStringLiteral("葡萄牙语（葡萄牙）")},
        {QStringLiteral("it"), QStringLiteral("意大利语")},
        {QStringLiteral("ar"), QStringLiteral("阿拉伯语")},
        {QStringLiteral("hi"), QStringLiteral("印地语")},
        {QStringLiteral("th"), QStringLiteral("泰语")},
        {QStringLiteral("vi"), QStringLiteral("越南语")},
        {QStringLiteral("id"), QStringLiteral("印尼语")},
        {QStringLiteral("tr"), QStringLiteral("土耳其语")},
        {QStringLiteral("nl"), QStringLiteral("荷兰语")},
        {QStringLiteral("pl"), QStringLiteral("波兰语")},
        {QStringLiteral("uk"), QStringLiteral("乌克兰语")},
        {QStringLiteral("sv"), QStringLiteral("瑞典语")},
        {QStringLiteral("da"), QStringLiteral("丹麦语")},
        {QStringLiteral("fi"), QStringLiteral("芬兰语")},
        {QStringLiteral("no"), QStringLiteral("挪威语")},
        {QStringLiteral("cs"), QStringLiteral("捷克语")},
        {QStringLiteral("el"), QStringLiteral("希腊语")},
        {QStringLiteral("he"), QStringLiteral("希伯来语")},
        {QStringLiteral("iw"), QStringLiteral("希伯来语")},
        {QStringLiteral("hu"), QStringLiteral("匈牙利语")},
        {QStringLiteral("ro"), QStringLiteral("罗马尼亚语")},
        {QStringLiteral("bg"), QStringLiteral("保加利亚语")},
        {QStringLiteral("hr"), QStringLiteral("克罗地亚语")},
        {QStringLiteral("sr"), QStringLiteral("塞尔维亚语")},
        {QStringLiteral("sk"), QStringLiteral("斯洛伐克语")},
        {QStringLiteral("sl"), QStringLiteral("斯洛文尼亚语")},
        {QStringLiteral("lt"), QStringLiteral("立陶宛语")},
        {QStringLiteral("lv"), QStringLiteral("拉脱维亚语")},
        {QStringLiteral("et"), QStringLiteral("爱沙尼亚语")},
        {QStringLiteral("fa"), QStringLiteral("波斯语")},
        {QStringLiteral("ur"), QStringLiteral("乌尔都语")},
        {QStringLiteral("bn"), QStringLiteral("孟加拉语")},
        {QStringLiteral("ca"), QStringLiteral("加泰罗尼亚语")},
        {QStringLiteral("af"), QStringLiteral("南非荷兰语")},
        {QStringLiteral("fil"), QStringLiteral("菲律宾语")},
        {QStringLiteral("ms"), QStringLiteral("马来语")},
        {QStringLiteral("is"), QStringLiteral("冰岛语")},
        {QStringLiteral("ga"), QStringLiteral("爱尔兰语")},
        {QStringLiteral("cy"), QStringLiteral("威尔士语")},
        {QStringLiteral("eo"), QStringLiteral("世界语")},
        {QStringLiteral("la"), QStringLiteral("拉丁语")},
        {QStringLiteral("sw"), QStringLiteral("斯瓦希里语")},
    };
    if (const auto it = kNames.constFind(code); it != kNames.constEnd())
        return *it;
    // 地区变体归基础语言（fr-CA 之外未列的变体）；认不出原样显，不猜。
    const QString base = code.section(QLatin1Char('-'), 0, 0);
    if (const auto it = kNames.constFind(base); it != kNames.constEnd())
        return *it;
    return code;
}

QString subtitleLanguageMenuItem(const QString &code)
{
    const QString label = subtitleLanguageLabel(code);
    if (label == code)
        return code;
    return QStringLiteral("%1 (%2)").arg(label, code);
}

QString subtitleSelectionSummary(const QStringList &languages)
{
    if (languages.isEmpty())
        return QStringLiteral("不下载");
    if (languages.size() == 1)
        return subtitleLanguageLabel(languages.first());
    return QStringLiteral("%1 种语言").arg(languages.size());
}

QStringList subtitlePresetLabels()
{
    return {QStringLiteral("不下载"),
            QStringLiteral("中文+英文"),
            QStringLiteral("全部可用语言")};
}

} // namespace octograb
