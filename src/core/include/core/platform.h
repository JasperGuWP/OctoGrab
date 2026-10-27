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

} // namespace platforms

// 认得出名字的平台。路由表只接受这些键：yt-dlp 覆盖上千个站点，逐个列进表里没有意义，
// 表里放的是「有专用后端、需要表态」的那几个。
QStringList knownPlatforms();

// URL → 平台名。认不出返回空串，那时路由走通用后端——认不出就认不出，不猜。
QString platformForUrl(const QUrl &url);

} // namespace octograb
