#pragma once

#include <QString>
#include <QStringList>
#include <QStringView>

#include <core/tier.h>

namespace octograb::douyin {

// 这一份是纯函数：生成的配置内容、命令行、档位翻译与失败原因翻译都在这里，
// 起进程与扫临时区在 DouyinAdapter 里。分开是为了能测——本机不装上游也测得到。

// 每次下载生成一份 config.yml 的内容。上游的 `-u` 只是往配置文件的 link 列表里**追加**，
// 而配置文件不存在会直接退出，所以「只下一条」也得有一个配置文件；那就每次生成一个，
// 不去改用户目录里的那份。
//
// 只写必需的键加上明确要关掉的附件开关：键名照抄上游 config.example.yml，多写一个不认识的键
// 就是多一个让上游报错的机会。cookie 一律不写——上游自己会去它目录下的 config/cookies.json 找，
// 那是票 07 的登录态，这里替它编一个值等于把「没登录」藏起来。
//
// videoQuality 是 videoQualityFor() 翻出来的那个值，不由调用方自己拼。
QString configYaml(const QString &url, const QString &runDirectory, const QString &videoQuality);

// 档位 → 上游 config.yml 的 video_quality 值。翻译发生在适配器内部（spec 档位节），
// 这里是它纯函数的那一半。
//
// 上游认 original / highest / lowest / 1440p…360p（2026-10-31 读上游 config.example.yml
// 与 core/downloader_base.py 的 _QUALITY_TARGET_WIDTH 核实），**认不出的值它按 highest 处理**——
// 那是一次界面上看不见的降级，所以翻不出来的档不递过去，由 mediaTypeSupport / qualitySupport
// 标成不可用、在界面上灰掉。「原始」对上上游的 original（探测上传原片，可比最高转码档大数倍），
// 与「最高可用」的 highest（只在转码阶梯里挑）不是同一档。
QString videoQualityFor(QualityTier quality);

// 这个后端兑现不了的档，以及为什么。音频档不实现是 spec 的 Out of Scope（能力不对等，
// UI 灰掉而非实现）；4K 是上游质量阶梯的真实上限决定的。
TierSupport mediaTypeSupport(MediaType mediaType);
TierSupport qualitySupport(QualityTier quality);

// 命令行：run.py 加配置文件。解释器（python）由调用方决定，它跟自备目录的环境有关。
QStringList downloadArguments(const QString &douyinDirectory, const QString &configPath);

// 上游输出 → 一句用户能看懂的失败原因（ui.md：两句封顶，不贴后端原文）。
//
// 特征串摘自 2026-10-27 读到的上游源码（core/item_reasons.py 的 FAIL_DETAIL_UNAVAILABLE、
// api_client.py 的 ArgusSecurityPlugin 与 LoginRequiredError），**不是录制的真实输出**：
// 本机没装上游，装好之后要按它实际打印的文字校准这张表。
QString failureReason(QStringView backendOutput);

} // namespace octograb::douyin
