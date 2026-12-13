#pragma once

#include <QHash>
#include <QString>

#include <core/backendid.h>

namespace octograb {

// 通用后端：路由表没有意见时的默认选择，也是专用后端失败后的回退目标（GLOSSARY.md）。
inline constexpr BackendId kGenericBackend = BackendId::YtDlp;

// 「平台 → 默认适配器」的可配置路由表（spec 路由节）。
//
// 抖音的默认是 douyin-downloader，那是用户政策而不是技术最优解：上游 README 自述抖音风控
// 当前挡住 CLI 的单视频下载，所以这条默认在实践中大概率每次都走回退。spec 的 Further Notes
// 明写「不得在实现中偷偷改回」，于是它照写在这里，后果由出处如实反映。
class Router
{
public:
    Router();

    // 表里没有的平台走通用后端。
    BackendId backendForPlatform(const QString &platform) const;

    // 认不出的平台返回 false、表不变：凭空造一个键等于往表里添一条永远查不到的行，
    // 而设置窗显示的路由表就会多出一行假平台。
    bool setDefaultBackend(const QString &platform, BackendId backend);

private:
    QHash<QString, BackendId> m_defaults;
};

} // namespace octograb
