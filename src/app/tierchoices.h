#pragma once

#include <optional>

#include <QStringList>

#include <core/tier.h>

namespace octograb {

// 档位在界面上的样子。核心枚举故意不含「4K」「最高可用」这类叫法（core/tier.h 只写分辨率
// 数字，因为翻译时要拿去和后端的高度上限比），显示名是界面词汇，只在这里出现一次：
// 下拉的列表与「下标 → 档位」的翻译出自同一张表，两边不可能跑偏。
QStringList mediaTypeLabels();
QStringList qualityTierLabels();

// 默认选中项由 TierSelection 自己的默认值反查，不另写一份下标常量。
int defaultMediaTypeIndex();
int defaultQualityTierIndex();

// 下标越界返回 std::nullopt：界面递回来的下标是唯一输入，不能拿它直接索引枚举表。
std::optional<TierSelection> tierSelection(int mediaTypeIndex, int qualityTierIndex);

} // namespace octograb
