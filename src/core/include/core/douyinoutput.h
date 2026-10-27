#pragma once

#include <QString>
#include <QStringList>
#include <QStringView>

namespace octograb::douyin {

// 这一份是纯函数：生成的配置内容、命令行、失败原因翻译都在这里，
// 起进程与扫临时区在 DouyinAdapter 里。分开是为了能测——本机不装上游也测得到。

// 每次下载生成一份 config.yml 的内容。上游的 `-u` 只是往配置文件的 link 列表里**追加**，
// 而配置文件不存在会直接退出，所以「只下一条」也得有一个配置文件；那就每次生成一个，
// 不去改用户目录里的那份。
//
// 只写必需的键加上明确要关掉的附件开关：键名照抄上游 config.example.yml，多写一个不认识的键
// 就是多一个让上游报错的机会。cookie 一律不写——上游自己会去它目录下的 config/cookies.json 找，
// 登录态是票 07 的事，这里替它编一个值等于把「没登录」藏起来。
QString configYaml(const QString &url, const QString &runDirectory);

// 命令行：run.py 加配置文件。解释器（python）由调用方决定，它跟自备目录的环境有关。
QStringList downloadArguments(const QString &douyinDirectory, const QString &configPath);

// 上游输出 → 一句用户能看懂的失败原因（ui.md：两句封顶，不贴后端原文）。
//
// 特征串摘自 2026-10-27 读到的上游源码（core/item_reasons.py 的 FAIL_DETAIL_UNAVAILABLE、
// api_client.py 的 ArgusSecurityPlugin 与 LoginRequiredError），**不是录制的真实输出**：
// 本机没装上游，装好之后要按它实际打印的文字校准这张表。
QString failureReason(QStringView backendOutput);

} // namespace octograb::douyin
