#include <core/router.h>

#include <core/platform.h>

namespace octograb {

Router::Router()
{
    m_defaults.insert(platforms::kDouyin, BackendId::DouyinDownloader);
}

BackendId Router::backendForPlatform(const QString &platform) const
{
    return m_defaults.value(platform, kGenericBackend);
}

bool Router::setDefaultBackend(const QString &platform, BackendId backend)
{
    if (!knownPlatforms().contains(platform))
        return false;

    m_defaults.insert(platform, backend);
    return true;
}

} // namespace octograb
