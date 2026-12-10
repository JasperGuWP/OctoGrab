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

// 单项的显示名。盒面摘要要拿它拼，与子菜单里的字出自同一张表。
QString containerFormatLabel(ContainerFormat container);

// 盒面摘要只报封装（「保持原样」/「MP4」/「MKV」）；编码详情不上盒面，
// 留在子菜单的勾里（2026-11-30 用户反馈「格式菜单不需要显示详情」）。
QString formatSummary(const FormatSelection &format);

// 音频格式（v0.3 票 06）：类型=音频时格式盒换的单级四项「保持原样 / MP3 / M4A / OGG」。
// 与视频那两张表同一个分工：labels / 下标 ↔ 枚举 ↔ 显示名出自同一张表。
QStringList audioFormatLabels();
std::optional<AudioFormat> audioFormatAt(int index);
int audioFormatIndexFor(AudioFormat format);
QString audioFormatLabel(AudioFormat format);
// 音频盒面摘要即当前格式名（单级菜单，无编码详情可藏）。
QString audioFormatSummary(AudioFormat format);

} // namespace octograb