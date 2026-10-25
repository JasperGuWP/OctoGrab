#include "appsession.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <core/medialibrary.h>

#include "tierchoices.h"

namespace octograb {

namespace {

// yt-dlp 的路径本票由设置项手动指定，但设置页属票 07（ui.md 把「yt-dlp 路径」列在设置页里）。
// 在设置页出现之前，取值顺序是「已持久化的值 → 环境变量 → PATH 上的 yt-dlp」，界面上只读显示，
// 找不到就明说找不到——不给第二个入口，07 的设置页是唯一的编辑处。
QString configuredYtdlpPath()
{
    const QString stored =
        QSettings().value(QStringLiteral("backend/ytdlp/executablePath")).toString();
    if (!stored.isEmpty())
        return stored;

    const QString fromEnvironment = qEnvironmentVariable("OCTOGRAB_YTDLP");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;

    return QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));
}

QString configuredLibraryDirectory()
{
    // 库目录的自定义入口在票 07 的设置页（用户故事 23）。在那之前只有默认位置：
    // 不读一个还没有人写的设置键——票 01 的 review 删过同一种「没有调用方的读取」。
    const QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return QDir(videos).filePath(QStringLiteral("OctoGrab"));
}

// 临时区：后端自己的输出目录一律视为临时区，产物入库前暂存于此（CONTEXT.md）。
// 它不进设置项——落哪儿不该由用户操心，也不该由适配器自己决定。
QString stagingDirectory()
{
    const QString temp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    return QDir(temp).filePath(QStringLiteral("octograb-staging"));
}

} // namespace

AppSession::AppSession(QObject *parent)
    : QObject(parent),
      m_ytdlpPath(configuredYtdlpPath()),
      m_adapter(m_ytdlpPath, stagingDirectory()),
      m_service(MediaLibrary{configuredLibraryDirectory()}),
      m_model(this)
{
    m_service.addAdapter(&m_adapter);

    connect(&m_service, &ApplicationService::resolvedEntriesChanged, this, [this] {
        syncModel();
        // 解析收尾却一条都没有：链接不对，或者后端失败了。可读的失败原因与一键重试属票 04，
        // 这里只说「没解析出条目」这个事实，否则界面上就是一片什么都没发生的安静。
        if (!m_service.isResolving() && m_service.resolvedEntries().isEmpty())
            setNotice(QStringLiteral("没解析出条目。检查链接是否指向一条公开的内容。"));
    });
    connect(&m_service, &ApplicationService::resolvingChanged, this, &AppSession::resolvingChanged);
    connect(&m_service, &ApplicationService::libraryChanged, this, &AppSession::syncModel);
    connect(&m_service,
            &ApplicationService::downloadProgressed,
            &m_model,
            &EntryListModel::applyProgress);
}

QAbstractItemModel *AppSession::entries()
{
    return &m_model;
}

bool AppSession::resolving() const
{
    return m_service.isResolving();
}

QString AppSession::notice() const
{
    return m_notice;
}

QString AppSession::libraryDirectory() const
{
    return m_service.library().directory();
}

QString AppSession::ytdlpPath() const
{
    return m_ytdlpPath;
}

bool AppSession::ytdlpReady() const
{
    if (m_ytdlpPath.isEmpty())
        return false;
    // 存进来的可能是一个绝对路径，也可能是裸名字（QProcess 会在 PATH 上找它），
    // 两种都得判得出来，否则界面上会一直说「没找到」。
    return QFileInfo::exists(m_ytdlpPath)
           || !QStandardPaths::findExecutable(m_ytdlpPath).isEmpty();
}

QStringList AppSession::mediaTypeLabels() const
{
    return octograb::mediaTypeLabels();
}

QStringList AppSession::qualityTierLabels() const
{
    return octograb::qualityTierLabels();
}

int AppSession::defaultMediaTypeIndex() const
{
    return octograb::defaultMediaTypeIndex();
}

int AppSession::defaultQualityTierIndex() const
{
    return octograb::defaultQualityTierIndex();
}

bool AppSession::resolveUrl(const QString &pastedText)
{
    setNotice(QString());

    // fromUserInput 会补 scheme：粘进来的常常是 "youtu.be/xxx" 这种没头的。
    const QUrl url = QUrl::fromUserInput(pastedText.trimmed());
    if (!url.isValid()) {
        setNotice(QStringLiteral("这不是一条可用的链接。检查是不是少粘了一段。"));
        return false;
    }
    if (!m_service.resolveUrl(url)) {
        setNotice(QStringLiteral("没有后端能处理这条链接。检查它指向的平台是否受支持。"));
        return false;
    }
    return true;
}

bool AppSession::download(int row, int mediaTypeIndex, int qualityTierIndex)
{
    const auto tier = tierSelection(mediaTypeIndex, qualityTierIndex);
    const auto entry = m_model.entryAt(row);
    if (!tier || !entry)
        return false;
    if (!m_service.download(*entry, *tier))
        return false;

    m_model.markDownloading(row);
    return true;
}

void AppSession::syncModel()
{
    m_model.sync(m_service.resolvedEntries(), m_service.library().entries());
}

void AppSession::setNotice(const QString &notice)
{
    if (m_notice == notice)
        return;
    m_notice = notice;
    emit noticeChanged();
}

} // namespace octograb
