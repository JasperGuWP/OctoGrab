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

// 原始 vcodec 串 → 友好名（v0.3 票 04）：av01→AV01、vp9/vp09→VP9、avc1→H.264、
// hev1/hvc1→H.265；认不出的取第一段原样（不猜）。空串进空串出。
QString videoCodecLabel(const QString &vcodec);

// 档位附注（v0.3 票 04）：「2160p · AV01 · 60fps · 约971MB」。永远带实际分辨率
// （档是上限，回退时如实显低档）；估算大小带「约」、实报不带；缺字段整段省略。
QString tierFormatDetail(const TierFormatCandidate &candidate);

// 字幕语言代码 → 中文友好名（v0.3 票 05）：zh-CN→简体中文、en→英语。认不出的原样显
// （照 videoCodecLabel 先例，不猜）；地区变体先查全码再归基础语言（pt-BR→葡萄牙语）。
QString subtitleLanguageLabel(const QString &code);
// 菜单项全文「友好名 (代码)」；友好名就是代码本身时只显代码，不重复括号。
QString subtitleLanguageMenuItem(const QString &code);
// 盒面摘要（收缩政策，照格式盒先例）：0 勾→「不下载」、1 勾→友好名、≥2 勾→「N 种语言」。
QString subtitleSelectionSummary(const QStringList &languages);
// Smart Mode 字幕预设三档标签（设置窗 yt-dlp 类），下标与 ytdlp::SubtitlePreset 同序。
QStringList subtitlePresetLabels();

} // namespace octograb
