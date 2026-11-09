#pragma once

#include <optional>

#include <QDate>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QUrl>

#include <core/mediaentry.h>
#include <core/tier.h>

namespace octograb::douyin {

// 这一份是纯函数：生成的配置内容、命令行、档位翻译、直投的载体行、产物元数据与失败原因
// 翻译都在这里，起进程与扫临时区在 DouyinAdapter 里。分开是为了能测——本机不装上游也测得到。

// 直投的载体行（票 17，ADR-0010）：上游没有「只取元数据」的模式，yt-dlp 对抖音又恒被挡住，
// 所以抖音链接的「解析」只能产出一条没有元数据的行。它是直投的唯一载体——下载按钮、失败态、
// 出处格与勾选全挂在它上面，run 结束时它消失、由入库的真元数据库行接手。
//
// 标题暂顶链接本身：此刻没有任何后端报过标题，而一行没有标题的行在列表里认不出来。
// 缩略图 / 时长 / 大小 / 作者 / 合集一律不填——后端没报就是没有，界面按「缺字段整段省略」
// 处理（ui.md 状态与反馈 4），填零值会在界面上显示成一个看得见的谎。
MediaEntry urlOnlyEntry(const QUrl &url);

// 一次 run 落下的一个产物的真元数据。
struct ProductMeta {
    // 内容 ID 是去重键的一半，也是库文件名最后那一段，空了 sidecar 就读不回来
    //（MediaLibrary::entryFromSidecar 会整条丢掉），所以它永远有值。
    QString contentId;
    QString title;
    QString author;
    std::optional<QDate> uploadDate;
};

// dataJson 是产物旁边那份同主名 `_data.json` 读出来的对象（内容是抖音的作品详情原样；
// 读不到就给一个空对象），fileStem 是产物的主名。
//
// 退路照 wechat 侧 parseStagedFileName 的同款形状：JSON 里没有的字段退到文件名，
// 文件名也认不出就整段主名顶标题——入库一条元数据少的，好过整条不入库。
ProductMeta productMeta(const QJsonObject &dataJson, const QString &fileStem);

// 每次下载生成一份 config.yml 的内容。上游的 `-u` 只是往配置文件的 link 列表里**追加**，
// 而配置文件不存在会直接退出，所以「只下一条」也得有一个配置文件；那就每次生成一个，
// 不去改用户目录里的那份。
//
// 只写必需的键加上明确要关掉的附件开关：键名照抄上游 config.example.yml，多写一个不认识的键
// 就是多一个让上游报错的机会。cookie 一律不写——上游自己会去它目录下的 config/cookies.json 找，
// 那是票 07 的登录态，这里替它编一个值等于把「没登录」藏起来。
//
// json 开着（票 17）：上游于是会在每个产物旁边落一份同主名的 `_data.json`，那是唯一能读到
// 真标题 / 作者 / 日期的地方——作者主页链接一次落下一整批，靠文件名认元数据会把整批的标题
// 都写成同一串。它不是附件开关，多落的那份 json 不会被当成产物（认产物只认视频扩展名）。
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
// 特征串摘自 2026-10-27 与 2026-11-09 读到的上游源码（core/item_reasons.py 的
// FAIL_DETAIL_UNAVAILABLE、api_client.py 的 ArgusSecurityPlugin 与 LoginRequiredError），
// **不是录制的真实输出**：本机没装上游，装好之后要按它实际打印的文字校准这张表。
QString failureReason(QStringView backendOutput);

// 零产物的那一次 run 是不是「上游认这条链接已经在它自己的下载历史里」。
// 特征串是上游 core/item_reasons.py 里那两句 SKIP_*（2026-11-09 核实），它们会被
// cli/progress_display.py 的「跳过 / 失败原因」表打到 stdout 上。
//
// 命中时零产物不是失败：那次 run 本来就没有新东西可下，占位行照样收尾，界面说一句 info 级的话。
// 一律当失败会把上游的正常 skip 涂成坏；一律当成功则会把真失败而锚点没匹配上的那次也涂成好。
bool runWasSkipped(QStringView backendOutput);

// 命中 skip 锚点时界面上那一句（info 级，ui.md 状态与反馈 9）。
QString emptyRunNotice();

} // namespace octograb::douyin
