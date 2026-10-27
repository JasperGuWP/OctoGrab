#include "appsession.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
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

// douyin-downloader 的自备目录（ADR-0003：这个后端由用户自备，OctoGrab 不拉取也不捆绑）。
// 取值顺序与 yt-dlp 路径一致：已持久化的值 → 环境变量。编辑入口同样是票 07 的设置页，
// 在那之前只有环境变量这一条路。空值是合法状态——用户没配就是没配，
// 那时下载以一句可读的原因失败、服务层接着回退到通用后端，路由默认表不因此偷偷改。
QString configuredDouyinDirectory()
{
    const QString stored = QSettings().value(QStringLiteral("backend/douyin/directory")).toString();
    if (!stored.isEmpty())
        return stored;

    return qEnvironmentVariable("OCTOGRAB_DOUYIN");
}

// 用哪个 Python 解释器跑上游。自备目录里的 venv 优先：上游要 Python 3.9+ 加一堆依赖，
// 装在系统 Python 上的可能性不大。真正的环境检测与缺失指引是票 07 的事，这里只做「有就用」。
QString pythonForDouyin(const QString &douyinDirectory)
{
    if (!douyinDirectory.isEmpty()) {
        const QString venv =
            QDir(douyinDirectory).filePath(QStringLiteral(".venv/Scripts/python.exe"));
        if (QFileInfo::exists(venv))
            return venv;
    }
    return QStandardPaths::findExecutable(QStringLiteral("python"));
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
      m_douyinAdapter(configuredDouyinDirectory(),
                      pythonForDouyin(configuredDouyinDirectory()),
                      stagingDirectory()),
      m_service(MediaLibrary{configuredLibraryDirectory()}),
      m_model(this)
{
    m_service.addAdapter(&m_adapter);
    // 没配目录也照样注册：路由默认表说抖音走 douyin-downloader，那是用户政策（spec 明写不得
    // 在实现中偷偷改回）。不注册等于把这条政策悄悄废掉，注册了则是一次可读的失败加一次回退。
    m_service.addAdapter(&m_douyinAdapter);

    connect(&m_service, &ApplicationService::resolvedEntriesChanged, this, [this] {
        syncModel();
        // 解析收尾却一条都没有：链接不对，或者后端失败了。两种说法不一样——
        // 后端给了原因就照它说（票 02 留到本票的那一句），没给才是「没解析出条目」。
        if (!m_service.isResolving() && m_service.resolvedEntries().isEmpty()) {
            const QString reason = m_service.resolveFailureReason();
            setNotice(reason.isEmpty()
                          ? QStringLiteral("没解析出条目。检查链接是否指向一条公开的内容。")
                          : reason);
        }
    });
    connect(&m_service, &ApplicationService::resolvingChanged, this, &AppSession::resolvingChanged);
    connect(&m_service, &ApplicationService::libraryChanged, this, &AppSession::syncModel);
    connect(&m_service,
            &ApplicationService::downloadProgressed,
            &m_model,
            &EntryListModel::applyProgress);
    // 回退穷尽之后才会到这里：行上留着原因，用户能就地看懂并再试一次（ui.md 反馈三级）。
    connect(&m_service, &ApplicationService::downloadFailed, &m_model, &EntryListModel::applyFailure);

    // 服务层在构造时已经扫过库目录：把它读出来的条目灌进模型，界面一开就看得见上次的库。
    // 等信号是不会等的，启动之后没有任何东西会变。
    syncModel();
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

QStringList AppSession::categoryLabels() const
{
    return EntryListModel::categoryLabels();
}

int AppSession::categoryIndex() const
{
    return m_categoryIndex;
}

QString AppSession::searchText() const
{
    return m_searchText;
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
    // 用户在出处那一格换选过后端就照他选的走（覆盖）；没换选、或这一行压根没有候选
    // （已入库的条目）就交给服务层按路由表决定。
    if (!m_service.download(*entry, *tier, m_model.backendChoiceAt(row)))
        return false;

    m_model.markDownloading(row);
    return true;
}

void AppSession::setBackendChoice(int row, int choice)
{
    m_model.setBackendChoice(row, choice);
}

void AppSession::setCategoryIndex(int index)
{
    const auto category = EntryListModel::categoryAt(index);
    // 认不出的下标不改状态：tab 递上来的下标是唯一输入，拿它去索引枚举表就会越界。
    if (!category || m_categoryIndex == index)
        return;

    m_categoryIndex = index;
    m_model.setCategory(*category);
    emit categoryIndexChanged();
}

void AppSession::setSearchText(const QString &text)
{
    if (m_searchText == text)
        return;

    m_searchText = text;
    m_model.setSearchText(text);
    emit searchTextChanged();
}

void AppSession::play(int row)
{
    const auto entry = m_model.entryAt(row);
    if (!entry || entry->libraryPath.isEmpty())
        return;

    // 交给系统的默认播放器：OctoGrab 不做播放，也不假装能替用户挑播放器。
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(entry->libraryPath)))
        setNotice(QStringLiteral("打不开这个文件。到库目录里看看它还在不在。"));
}

void AppSession::openContainingFolder(int row)
{
    const auto entry = m_model.entryAt(row);
    if (!entry || entry->libraryPath.isEmpty())
        return;

    // explorer 的 /select, 会在打开的窗口里选中这个条目；QDesktopServices 只能打开文件夹，
    // 几十条条目的库里让用户自己找等于没打开。"/select," 与路径要拆成两个参数，explorer 自己拼。
    QProcess::startDetached(QStringLiteral("explorer"),
                            {QStringLiteral("/select,"),
                             QDir::toNativeSeparators(entry->libraryPath)});
}

bool AppSession::removeEntry(const QString &libraryPath)
{
    if (!m_service.removeFromLibrary(libraryPath)) {
        setNotice(QStringLiteral("删不掉这个文件。它可能正被别的程序占用，关掉再试一次。"));
        return false;
    }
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
