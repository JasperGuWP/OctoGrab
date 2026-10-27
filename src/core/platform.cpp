#include <core/platform.h>

namespace octograb {

namespace {

// 认后缀而不是包含：notyoutube.com 不该被认进来（与票 02 判断 YouTube host 同一条理由）。
bool isDomainOrSubdomain(const QString &host, QLatin1StringView domain)
{
    if (host == domain)
        return true;
    if (host.size() <= domain.size() || !host.endsWith(domain))
        return false;
    return host.at(host.size() - domain.size() - 1) == QLatin1Char('.');
}

} // namespace

QStringList knownPlatforms()
{
    return {platforms::kYouTube, platforms::kDouyin, platforms::kX};
}

QString platformForUrl(const QUrl &url)
{
    const QString host = url.host().toLower();
    if (host.isEmpty())
        return {};

    if (isDomainOrSubdomain(host, QLatin1StringView{"youtube.com"})
        || isDomainOrSubdomain(host, QLatin1StringView{"youtu.be"})
        || isDomainOrSubdomain(host, QLatin1StringView{"youtube-nocookie.com"}))
        return platforms::kYouTube;

    // iesdouyin.com 是抖音分享链接与短链的域名，与 www.douyin.com 指向同一批内容。
    if (isDomainOrSubdomain(host, QLatin1StringView{"douyin.com"})
        || isDomainOrSubdomain(host, QLatin1StringView{"iesdouyin.com"}))
        return platforms::kDouyin;

    if (isDomainOrSubdomain(host, QLatin1StringView{"x.com"})
        || isDomainOrSubdomain(host, QLatin1StringView{"twitter.com"}))
        return platforms::kX;

    return {};
}

} // namespace octograb
