#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>

namespace octograb {

// 平台名。路由表的键、条目上的 platform 字段、库文件名里的 [平台] 三段用的是同一套名字，
// 而条目上那个名字来自 yt-dlp 的 extractor 字段，所以这里照抄它的叫法而不另起一套：
// 同一条内容经两个后端进来时，去重键（平台 + 内容 ID）才对得上。
// X 的名字是 "twitter"——yt-dlp 的 extractor 到今天还叫这个。
namespace platforms {

inline const QString kYouTube = QStringLiteral("youtube");
inline const QString kDouyin = QStringLiteral("douyin");
inline const QString kX = QStringLiteral("twitter");
// 视频号没有 yt-dlp extractor（本机 2026.10.26 版的 --list-extractors 里查过），
// 所以这个名字照它自己那个后端的叫法：wx_channels_download 的平台 id 就是 wxchannels。
// 它不进 knownPlatforms()——路由表只列"有后端接这个平台的链接"的平台，而视频号没有 URL 入口。
inline const QString kWeChatChannels = QStringLiteral("wxchannels");

} // namespace platforms

// 认得出名字的平台。路由表只接受这些键：yt-dlp 覆盖上千个站点，逐个列进表里没有意义，
// 表里放的是「有专用后端、需要表态」的那几个。
QStringList knownPlatforms();

// URL → 平台名。认不出返回空串，那时路由走通用后端——认不出就认不出，不猜。
QString platformForUrl(const QUrl &url);

// platformForUrl 的反方向：给一个平台名，回一条属于它的代表性链接。
//
// 路由表编辑器要问"这个平台能选哪些后端"，而适配器只按 URL 声明自己接不接
// （accepts(url)），没有"我支持哪些平台"这个独立问题，所以拿一条代表性链接去问它。
// 认不出的平台返回无效 URL——那时编辑器就该什么都不列，而不是列一堆选了也没用的后端。
QUrl sampleUrlForPlatform(const QString &platform);

} // namespace octograb
