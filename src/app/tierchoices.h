#pragma once

#include <optional>

#include <QStringList>

#include <core/tier.h>

namespace octograb {

// 档位在界面上的样子。核心枚举故意不含「4K」「最高可用」这类叫法（core/tier.h 只写分辨率
// 数字，因为翻译时要拿去和后端的高度上限比），显示名是界面词汇，只在这里出现一次：
// 下拉的列表、「下标 → 档位」与「档位 → 下标」的翻译出自同一张表，加一档不会漏掉一个方向。
QStringList mediaTypeLabels();
QStringList qualityTierLabels();

// 默认选中项由 TierSelection 自己的默认值反查，不另写一份下标常量。
// 注意这是**内置**默认；用户改过的默认档位存在 QSettings 里，由 AppSession 读。
int defaultMediaTypeIndex();
int defaultQualityTierIndex();

// 下标越界返回 std::nullopt：界面递回来的下标是唯一输入，不能拿它直接索引枚举表。
std::optional<TierSelection> tierSelection(int mediaTypeIndex, int qualityTierIndex);
std::optional<MediaType> mediaTypeAt(int mediaTypeIndex);
std::optional<QualityTier> qualityTierAt(int qualityTierIndex);

// 反方向。表里没有的枚举返回 -1 —— 那说明这张表漏了一档，调用方据此不选中任何一项，
// 比默默落到第 0 项好：落错档用户看不出，空着的下拉一眼就看得见。
int mediaTypeIndexFor(MediaType mediaType);
int qualityTierIndexFor(QualityTier quality);

// 单项的显示名。「已改用「视频」」这类句子要拿它拼，与下拉里的字出自同一张表。
QString mediaTypeLabel(MediaType mediaType);
QString qualityTierLabel(QualityTier quality);

} // namespace octograb
