#pragma once

#include <optional>

#include <QStringList>

#include <core/format.h>

namespace octograb {

// 格式在界面上的样子（票 22，照 tierchoices 先例）：下拉的列表、「下标 → 枚举」与
// 「枚举 → 下标」的翻译出自同一张表，加一项不会漏掉一个方向。
QStringList containerFormatLabels();
QStringList videoCodecLabels();

// 下标越界返回 std::nullopt：界面递回来的下标是唯一输入，不能拿它直接索引枚举表。
std::optional<ContainerFormat> containerFormatAt(int index);
std::optional<VideoCodec> videoCodecAt(int index);

// 反方向。表里没有的枚举返回 -1（理由同 tierchoices）。
int containerFormatIndexFor(ContainerFormat container);
int videoCodecIndexFor(VideoCodec codec);

// 单项的显示名。盒面摘要（「MP4 · H.265」）要拿它拼，与子菜单里的字出自同一张表。
QString containerFormatLabel(ContainerFormat container);
QString videoCodecLabel(VideoCodec codec);

// 盒面摘要：保持原样时只有「保持原样」四个字；选了目标就是「MP4 · H.265」这种两维拼法。
QString formatSummary(const FormatSelection &format);

} // namespace octograb