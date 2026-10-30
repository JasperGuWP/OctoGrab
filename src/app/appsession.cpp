#include "appsession.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QUrl>
#include <QVariantMap>

#include <core/backendid.h>
#include <core/medialibrary.h>
#include <core/platform.h>
#include <core/ytdlpoutput.h>

#include "tierchoices.h"

namespace octograb {

namespace {

// 设置键。全项目只在这一处出现字面量：散在各处的键名改一个漏一个，
// 表现出来是"设置存了但重启就没了"，很难查。
const QLatin1StringView kKeyYtdlpOverride{"backend/ytdlp/executablePath"};
const QLatin1StringView kKeyDouyinDirectory{"backend/douyin/directory"};
const QLatin1StringView kKeyLibraryDirectory{"library/directory"};
const QLatin1StringView kKeyThemeMode{"appearance/themeMode"};
const QLatin1StringView kKeyRoutePrefix{"route/"};
const QLatin1StringView kKeyProvisioningDeclined{"provisioning/declined"};
// 代理进程的 pid。OctoGrab 自己崩了之后，下一次起来还要能把那个进程收掉：
// 接过来的代理不是我们的子进程，杀不到，只能按记下来的 pid 找它。
const QLatin1StringView kKeyWeChatProxyPid{"backend/wechat/proxyPid"};

QString storedValue(const QString &key)
{
    return QSettings().value(key).toString().trimmed();
}

void storeValue(const QString &key, const QString &value)
{
    QSettings settings;
    // 空值要 remove 而不是存一个空串：留着空键，下一次读的时候分不清
    // "用户显式清空了"与"从来没设过"，而这两件事在这里含义相同、在别处未必。
    if (value.isEmpty())
        settings.remove(key);
    else
        settings.setValue(key, value);
}

// 库目录。票 02 刻意只留默认值、不读一个还没人写的键；票 07 的设置页出现了，读侧补上。
QString resolvedLibraryDirectory()
{
    const QString stored = storedValue(QString::fromLatin1(kKeyLibraryDirectory));
    if (!stored.isEmpty())
        return stored;

    const QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return QDir(videos).filePath(QStringLiteral("OctoGrab"));
}

// 自备目录的取值顺序：已持久化的值 → 环境变量。环境变量留着是给验收与临时切换用的覆盖，
// 不是主入口——设置页才是。
QString resolvedDouyinDirectory()
{
    const QString stored = storedValue(QString::fromLatin1(kKeyDouyinDirectory));
    if (!stored.isEmpty())
        return stored;

    return qEnvironmentVariable("OCTOGRAB_DOUYIN").trimmed();
}

QString resolvedYtdlpOverride()
{
    const QString stored = storedValue(QString::fromLatin1(kKeyYtdlpOverride));
    if (!stored.isEmpty())
        return stored;

    return qEnvironmentVariable("OCTOGRAB_YTDLP").trimmed();
}

// 临时区：后端自己的输出目录一律视为临时区，产物入库前暂存于此（CONTEXT.md）。
// 它不进设置项——落哪儿不该由用户操心，也不该由适配器自己决定。
QString stagingDirectory()
{
    const QString temp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    return QDir(temp).filePath(QStringLiteral("octograb-staging"));
}

// 微信后端的临时区是它自己的一个子目录：认产物靠"这个目录里出现了什么视频"，
// 与 douyin 的产物混在同一层就会认错人。
QString wechatStagingDirectory()
{
    return QDir(stagingDirectory()).filePath(QStringLiteral("wechat"));
}

// 微信后端的运行时目录：我们生成的 config.yaml 与上游自己的 data.db 都落在这里。
// 不进托管副本那一层——那是"装了什么"的地方，升级会整包重解，运行时状态混在里面会被覆盖。
QString wechatRuntimeDirectory()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return QDir(base).filePath(QStringLiteral("wechat"));
}

// 平台的显示名。路由表的键用的是 yt-dlp 的 extractor 名（platform.h），
// 那是给去重键与文件名用的，不是给人看的。
QString platformLabel(const QString &platform)
{
    if (platform == platforms::kYouTube)
        return QStringLiteral("YouTube");
    if (platform == platforms::kDouyin)
        return QStringLiteral("抖音");
    if (platform == platforms::kX)
        return QStringLiteral("X");
    return platform;
}

} // namespace

AppSession::AppSession(QObject *parent)
    : QObject(parent),
      m_ytdlpOverride(resolvedYtdlpOverride()),
      m_douyinDirectory(resolvedDouyinDirectory()),
      m_provisioner(defaultBackendRoot(), &m_transfer),
      m_adapter(QString(), stagingDirectory()),
      m_douyinAdapter(QString(), QString(), stagingDirectory()),
      m_wechat(QString(), wechatRuntimeDirectory(), wechatStagingDirectory()),
      m_service(MediaLibrary{resolvedLibraryDirectory()}),
      m_model(this),
      m_backendCards(this)
{
    m_service.addAdapter(&m_adapter);
    // 没配目录也照样注册：路由默认表说抖音走 douyin-downloader，那是用户政策（spec 明写不得
    // 在实现中偷偷改回）。不注册等于把这条政策悄悄废掉，注册了则是一次可读的失败加一次回退。
    m_service.addAdapter(&m_douyinAdapter);
    // 微信后端不进路由：视频号没有 URL 入口，粘进来的链接一条也不会分派给它（ADR-0002）。
    // 服务层从它这儿只收"临时区里出现了一个写完的产物"，收到就入库。
    m_service.addWeChatAdapter(&m_wechat);

    connect(&m_service, &ApplicationService::resolvedEntriesChanged, this, [this] {
        syncModel();
        // 解析收尾却一条都没有：链接不对，或者后端失败了。两种说法不一样——
        // 后端给了原因就照它说（票 02 留到票 04 的那一句），没给才是「没解析出条目」。
        if (!m_service.isResolving() && m_service.resolvedEntries().isEmpty()) {
            const QString reason = m_service.resolveFailureReason();
            setNotice(reason.isEmpty()
                          ? QStringLiteral("没解析出条目。检查链接是否指向一条公开的内容。")
                          : reason);
        }
    });
    connect(&m_service, &ApplicationService::resolvingChanged, this, &AppSession::resolvingChanged);
    connect(&m_service, &ApplicationService::libraryChanged, this, &AppSession::syncModel);
    connect(&m_model, &EntryListModel::selectionChanged, this, &AppSession::selectionChanged);
    connect(&m_service,
            &ApplicationService::downloadProgressed,
            &m_model,
            &EntryListModel::applyProgress);
    // 回退穷尽之后才会到这里：行上留着原因，用户能就地看懂并再试一次（ui.md 反馈三级）。
    connect(&m_service, &ApplicationService::downloadFailed, &m_model, &EntryListModel::applyFailure);

    // 供给状态变了（下载进度、装完、查更新回来）就重算一遍接线与卡片。
    // refreshBackends 内部只在生效路径真变了时才重探版本，所以进度每来一次调它也不贵。
    connect(&m_provisioner,
            &BackendProvisioner::suppliesChanged,
            this,
            &AppSession::refreshBackends);

    // 探针回来之前先给一版静态结论，回来之后补上依赖那几项。
    m_probeDirectory = m_douyinDirectory;
    connect(&m_probe, &DouyinEnvironmentProbe::finished, this, [this](const ProbeResult &result) {
        // 用户在探针跑着的时候换了目录：这份结论说的是上一个目录，采纳就会张冠李戴。
        if (m_probeDirectory != m_douyinDirectory)
            return;
        m_douyinEnvironment = applyProbeResult(m_douyinEnvironment, result);
        refreshBackendCards();
        emit backendsChanged();
    });

    // 代理状态变了：状态卡重算、工具条芯片重画。pid 也在这里记下来——OctoGrab 自己崩了之后，
    // 下一次起来还要能按它把那个进程收掉（接过来的代理不是我们的子进程，杀不到）。
    connect(&m_wechat, &WeChatAdapter::stateChanged, this, [this] {
        const ProxyState state = m_wechat.state();
        // pid 只在"我们真起了一个进程"时记；进程一不在就清掉，
        // 留一个死 pid 会让下一次启动去 taskkill 一个被复用了的无辜进程。
        if (state == ProxyState::Running && m_wechat.proxyProcessId() > 0)
            storeValue(QString::fromLatin1(kKeyWeChatProxyPid),
                       QString::number(m_wechat.proxyProcessId()));
        else
            storeValue(QString::fromLatin1(kKeyWeChatProxyPid), QString());

        refreshBackendCards();
        emit proxyStateChanged();
        // 启动失败要在设置页顶上说一句：卡上那句在设置页里，而用户点完「启动代理」
        // 可能已经切回主屏去等微信那边了。重试成功（或放弃）时这句必须走，
        // 不然界面会一边说"运行中"一边留着上一次的失败原因。
        if (state == ProxyState::Failed) {
            m_proxyFailureNotice = m_wechat.detail();
            setSettingsWarning(m_proxyFailureNotice);
        } else if (!m_proxyFailureNotice.isEmpty()) {
            m_proxyFailureNotice.clear();
            setSettingsNotice(QString());
        }
    });

    // 退出时把代理收掉。不收的话系统代理还指着一个死端口，用户看到的是"网断了"，
    // 而那时窗口已经没了，他没有任何入口能把它关掉。
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { m_wechat.shutdown(); });

    loadPersistedSettings();

    // 供给状态先按磁盘读一遍（不发网络请求），于是三张卡在窗口出现时就有版本可显示。
    m_provisioner.rescan();
    refreshDouyinEnvironment();
    m_ytdlpPath = resolveYtdlpPath();
    m_adapter.setExecutablePath(m_ytdlpPath);
    // 微信后端只有托管副本这一个来源：它不像 yt-dlp 那样在 PATH 上有一份也有意义
    //（跑起来的代理要与我们生成的配置、临时区对得上，随便一份 exe 对不上）。
    m_wechat.setExecutablePath(m_provisioner.managedExecutable(BackendId::WxChannelsDownload));
    refreshBackendCards();
    probeYtdlpVersion();

    // 服务层在构造时已经扫过库目录：把它读出来的条目灌进模型，界面一开就看得见上次的库。
    // 等信号是不会等的，启动之后没有任何东西会变。
    syncModel();

    // 上一次没退干净、或用户自己起过一份：把它接过来，于是「停止代理」还能用。
    // 不接的话界面上会说"已停止"，而整机的流量还在那份代理里走着。
    m_wechat.adoptIfRunning(storedValue(QString::fromLatin1(kKeyWeChatProxyPid)).toLongLong());

    // 首次运行的下载确认要在一切都就位之后再问：那时候才知道到底缺哪几个。
    m_provisioningOfferVisible = !QSettings()
                                        .value(QString::fromLatin1(kKeyProvisioningDeclined), false)
                                        .toBool()
                                 && (m_provisioner.supply(BackendId::YtDlp).state
                                         == SupplyState::NotInstalled
                                     || m_provisioner.supply(BackendId::WxChannelsDownload).state
                                            == SupplyState::NotInstalled);

    // "并保持更新"（spec 故事 29）是每次启动的事，不只是首次运行那一次：两次 GET 的代价
    // 换"有新版本自己会说出来"，比让用户记得点「检查后端更新」可靠。查只更新 latestVersion，
    // 不下载，所以没确认过下载的用户也不会被偷偷拉流量。
    m_provisioner.checkForUpdates();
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

QString AppSession::settingsNotice() const
{
    return m_settingsNotice;
}

QString AppSession::settingsNoticeTone() const
{
    return m_settingsNoticeTone;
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
    return ytdlpFileAvailable();
}

QString AppSession::ytdlpOverride() const
{
    return m_ytdlpOverride;
}

QString AppSession::douyinDirectory() const
{
    return m_douyinDirectory;
}

QString AppSession::backendRoot() const
{
    return m_provisioner.backendRoot();
}

QStringList AppSession::themeModeLabels() const
{
    return {QStringLiteral("跟随系统"), QStringLiteral("浅色"), QStringLiteral("深色")};
}

int AppSession::themeMode() const
{
    return m_themeMode;
}

QVariantList AppSession::routeTable() const
{
    QVariantList rows;
    const QStringList platforms = knownPlatforms();
    for (const QString &platform : platforms) {
        const QList<BackendId> candidates =
            m_service.candidateBackends(sampleUrlForPlatform(platform));
        QStringList labels;
        int choiceIndex = -1;
        const BackendId current = m_service.routeDefault(platform);
        for (int index = 0; index < candidates.size(); ++index) {
            labels << backendName(candidates.at(index));
            if (candidates.at(index) == current)
                choiceIndex = index;
        }

        QVariantMap row;
        row.insert(QStringLiteral("platform"), platform);
        row.insert(QStringLiteral("platformLabel"), platformLabel(platform));
        row.insert(QStringLiteral("choices"), labels);
        row.insert(QStringLiteral("choiceIndex"), choiceIndex);
        // 候选只有一个时不给下拉：一个只有一项的选择器是在浪费一次点击，
        // 而且会让人以为这里能选出别的东西来。
        row.insert(QStringLiteral("editable"), candidates.size() > 1);
        rows.append(row);
    }
    return rows;
}

bool AppSession::provisioningOfferVisible() const
{
    return m_provisioningOfferVisible;
}

QString AppSession::provisioningOfferText() const
{
    return QStringLiteral("OctoGrab 要从上游的官方发行页下载它托管的两个后端可执行文件"
                          "（yt-dlp 与 wx_channels_download，合计数十 MB），装到下面这个目录。"
                          "douyin-downloader 不下载——它由你自备目录。");
}

QAbstractItemModel *AppSession::backendCards()
{
    return &m_backendCards;
}

QString AppSession::proxyStateLabel() const
{
    return proxyTextFor(m_wechat.state()).label;
}

QString AppSession::proxyStateTone() const
{
    return proxyTextFor(m_wechat.state()).tone;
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

int AppSession::selectedCount() const
{
    return m_model.selectedCount();
}

bool AppSession::allVisibleSelected() const
{
    return m_model.allVisibleSelected();
}

bool AppSession::someVisibleSelected() const
{
    return m_model.someVisibleSelected();
}

bool AppSession::selectionBarVisible() const
{
    return m_model.hasVisibleSelectableRows();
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

    // 排队态而不是下载态：服务层有并发上限，这一条可能还在等名额。
    // 进度事件一到，行自己会提成下载中。
    m_model.markQueued(row);
    return true;
}

void AppSession::toggleSelected(int row, bool selected)
{
    m_model.setSelected(row, selected);
}

void AppSession::setAllSelected(bool selected)
{
    m_model.setAllVisibleSelected(selected);
}

bool AppSession::downloadSelected(int mediaTypeIndex, int qualityTierIndex)
{
    const auto tier = tierSelection(mediaTypeIndex, qualityTierIndex);
    const QList<DownloadRequest> requests = m_model.selectedRequests();
    if (!tier || requests.isEmpty())
        return false;

    const QList<DownloadRequest> accepted = m_service.downloadBatch(requests, *tier);
    if (accepted.isEmpty()) {
        // 一条都没收下：这些链接没有后端接得了。行还挂着勾选，用户能改完再点一次。
        setNotice(QStringLiteral("这批条目一条都没能开始下载。检查它们指向的平台是否受支持。"));
        return false;
    }

    // 只把真收下的那些行标成排队中：downloadBatch 会丢掉没有后端接的条目，
    // 把没被收下的行也标成排队中，它就会永远停在那一态。
    m_model.markQueuedFor(accepted);
    setNotice(QString());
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

// ---- 设置页 ----

void AppSession::installBackend(int row)
{
    const auto backend = m_backendCards.backendAt(row);
    if (!backend)
        return;
    // 不托管的后端（douyin-downloader）在这里什么都不发生：install 认不出它就返回。
    // 界面上那颗按钮本来也不会亮，这一层只是不把"点了没反应"变成崩溃。
    m_provisioner.install(*backend);
}

void AppSession::checkForBackendUpdates()
{
    setSettingsNotice(QStringLiteral("正在向上游查最新版…"));
    m_provisioner.checkForUpdates();
}

void AppSession::recheckBackend(int row)
{
    const auto backend = m_backendCards.backendAt(row);
    if (!backend)
        return;

    switch (*backend) {
    case BackendId::DouyinDownloader:
        refreshDouyinEnvironment();
        setSettingsNotice(QStringLiteral("重新检测完了。"));
        return;
    case BackendId::YtDlp:
        m_provisioner.rescan();
        refreshBackends();
        return;
    case BackendId::WxChannelsDownload:
        // 走 refreshBackends 而不是只重算卡片：可执行文件的路径也要跟着托管副本重扫一遍，
        // 不然刚装好的那一份要等到下一次供给变化才被认出来。
        m_provisioner.rescan();
        refreshBackends();
        return;
    }
}

void AppSession::startDouyinCookieLogin()
{
    const QString reason =
        startCookieLogin(m_douyinEnvironment.directory, m_douyinEnvironment.pythonExecutable);
    if (!reason.isEmpty()) {
        setSettingsWarning(reason);
        return;
    }
    // 那个终端窗口不归本程序管，什么时候登录完只有人知道，所以这里只说"已经拉起来了"，
    // 不装作能等到结果。
    emit cookieLoginStarted();
    setSettingsNotice(QStringLiteral("登录终端已经打开。按它的提示扫码，完成后回这里点「重新检测」。"));
}

void AppSession::setYtdlpOverride(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (trimmed == m_ytdlpOverride)
        return;

    m_ytdlpOverride = trimmed;
    storeValue(QString::fromLatin1(kKeyYtdlpOverride), trimmed);
    refreshBackends();
}

void AppSession::setDouyinDirectory(const QString &path)
{
    const QString trimmed = QDir::toNativeSeparators(path.trimmed());
    if (trimmed == m_douyinDirectory)
        return;

    m_douyinDirectory = trimmed;
    storeValue(QString::fromLatin1(kKeyDouyinDirectory), trimmed);
    m_probeDirectory = trimmed;
    refreshDouyinEnvironment();
    m_service.backendsChanged();
    emit backendsChanged();
}

void AppSession::setLibraryDirectory(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty() || trimmed == libraryDirectory())
        return;

    storeValue(QString::fromLatin1(kKeyLibraryDirectory), trimmed);
    m_service.setLibraryDirectory(trimmed);
    syncModel();
    emit libraryDirectoryChanged();
    // 换目录不搬文件，这件事得说出来：不说，用户会以为旧目录里那批跟着过来了。
    setSettingsNotice(QStringLiteral("库目录换好了，媒体文件没有跟着搬。旧目录里的条目要在原地找。"));
}

void AppSession::setThemeMode(int mode)
{
    const int clamped = qBound(0, mode, 2);
    if (clamped == m_themeMode)
        return;

    m_themeMode = clamped;
    QSettings().setValue(QString::fromLatin1(kKeyThemeMode), clamped);
    applyThemeMode(clamped);
    emit themeModeChanged();
}

void AppSession::setRouteDefault(int row, int choice)
{
    const QStringList platforms = knownPlatforms();
    if (row < 0 || row >= platforms.size())
        return;

    const QString platform = platforms.at(row);
    const QList<BackendId> candidates =
        m_service.candidateBackends(sampleUrlForPlatform(platform));
    if (choice < 0 || choice >= candidates.size())
        return;

    const BackendId backend = candidates.at(choice);
    if (!m_service.setRouteDefault(platform, backend))
        return;

    // 存后端名而不是枚举下标：与 sidecar 里的出处同一个理由——下标一改顺序，
    // 存下来的偏好就全指错人。
    storeValue(QString::fromLatin1(kKeyRoutePrefix) + platform, backendName(backend));
    emit routeTableChanged();
}

void AppSession::acceptProvisioningOffer()
{
    m_provisioningOfferVisible = false;
    QSettings().remove(QString::fromLatin1(kKeyProvisioningDeclined));
    emit provisioningOfferChanged();
    m_provisioner.installMissing();
}

void AppSession::declineProvisioningOffer()
{
    m_provisioningOfferVisible = false;
    QSettings().setValue(QString::fromLatin1(kKeyProvisioningDeclined), true);
    emit provisioningOfferChanged();
}

void AppSession::copyText(const QString &text)
{
    if (text.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(text);
    setSettingsNotice(QStringLiteral("命令已复制到剪贴板。"));
}

void AppSession::startWeChatProxy()
{
    // 提权确认对话框在界面上（ui.md：需要确认的走对话框——提权与改系统代理都在这一档），
    // 走到这里就是已经确认过了。失败不返回布尔值：那是异步的，结果由状态卡与顶部那句报。
    m_wechat.start();
}

void AppSession::stopWeChatProxy()
{
    // 已经停了就什么都不说：那时按钮本该是禁的，界面上判错了也不该冒出一句"停好了"。
    if (m_wechat.state() == ProxyState::Stopped)
        return;

    m_wechat.stop();
    setSettingsNotice(QStringLiteral("代理停了，系统代理已经还原成启动之前的样子。"));
}

void AppSession::refreshBackends()
{
    const QString path = resolveYtdlpPath();
    if (path != m_ytdlpPath) {
        m_ytdlpPath = path;
        m_ytdlpVersion.clear();
        m_adapter.setExecutablePath(path);
        // 路由与"哪个后端能用"跟着变：已经解析出来的那些行要重算出处那一格。
        m_service.backendsChanged();
        probeYtdlpVersion();
    }
    // 托管副本刚装好（或升级完）时，微信那张卡上的起停那一行才亮得起来。
    m_wechat.setExecutablePath(m_provisioner.managedExecutable(BackendId::WxChannelsDownload));
    refreshBackendCards();
    emit backendsChanged();
}

void AppSession::refreshBackendCards()
{
    m_backendCards.sync(buildBackendCards(m_provisioner.supplies(),
                                          m_douyinEnvironment,
                                          m_ytdlpPath,
                                          m_ytdlpVersion,
                                          ytdlpFileAvailable(),
                                          WeChatProxyStatus{m_wechat.state(), m_wechat.detail()}));
}

void AppSession::refreshDouyinEnvironment()
{
    m_douyinEnvironment = detectDouyinEnvironment(m_douyinDirectory);
    // 解释器是按目录推出来的，所以目录与解释器要一起换：只换一个就会跑错 Python。
    m_douyinAdapter.setEnvironment(m_douyinDirectory, m_douyinEnvironment.pythonExecutable);
    m_probeDirectory = m_douyinDirectory;
    refreshBackendCards();
    emit backendsChanged();

    if (m_douyinEnvironment.probePending) {
        m_probe.run(m_douyinEnvironment.pythonExecutable,
                    m_douyinEnvironment.directory,
                    m_douyinEnvironment.requiredPackages);
    }
}

void AppSession::probeYtdlpVersion()
{
    if (m_versionProbe)
        return;
    // 托管副本在用时版本以安装清单为准（升级比较用的就是它），不必再起一次进程问：
    // 问了反而会在清单与文件对不上时给出两个互相打架的版本号。
    if (m_ytdlpPath == m_provisioner.managedExecutable(BackendId::YtDlp))
        return;
    if (!ytdlpFileAvailable()) {
        if (!m_ytdlpVersion.isEmpty()) {
            m_ytdlpVersion.clear();
            refreshBackendCards();
        }
        return;
    }

    m_versionProbe = new QProcess(this);
    m_versionProbe->setProgram(m_ytdlpPath);
    m_versionProbe->setArguments({QStringLiteral("--version")});

    connect(m_versionProbe,
            &QProcess::finished,
            this,
            [this](int, QProcess::ExitStatus) {
                const QByteArray output = m_versionProbe->readAllStandardOutput();
                m_versionProbe->deleteLater();
                m_versionProbe = nullptr;
                // 问不出版本不是错误：状态卡上省掉那一段就是了（ui.md：不显示"未知"）。
                m_ytdlpVersion = ytdlp::parseVersionOutput(output);
                refreshBackendCards();
                emit backendsChanged();
            });
    connect(m_versionProbe,
            &QProcess::errorOccurred,
            this,
            [this](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                m_versionProbe->deleteLater();
                m_versionProbe = nullptr;
            });

    m_versionProbe->start();
}

QString AppSession::resolveYtdlpPath() const
{
    // 取值顺序：设置项 → 环境变量 → 托管副本 → PATH。
    //
    // 托管副本排在 PATH 之前是有意的：PATH 上可能是包管理器装的一个 shim，
    // 它不跟着 OctoGrab 的升级检查走，排在前面就会让"有新版本"永远兑现不到实际用的那一份上。
    // 设置项与环境变量仍然优先——它们是显式覆盖，验收与临时切换都靠它们。
    if (!m_ytdlpOverride.isEmpty())
        return m_ytdlpOverride;

    const QString managed = m_provisioner.managedExecutable(BackendId::YtDlp);
    if (!managed.isEmpty())
        return managed;

    return QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));
}

bool AppSession::ytdlpFileAvailable() const
{
    if (m_ytdlpPath.isEmpty())
        return false;
    // 存进来的可能是一个绝对路径，也可能是裸名字（QProcess 会在 PATH 上找它），
    // 两种都得判得出来，否则界面上会一直说「没找到」。
    return QFileInfo::exists(m_ytdlpPath)
           || !QStandardPaths::findExecutable(m_ytdlpPath).isEmpty();
}

void AppSession::applyThemeMode(int mode)
{
    // ui.md：选浅/深时调 setColorScheme()，选回跟随时调 unsetColorScheme()。
    // Theme 单例的 dark 绑的是 Qt.styleHints.colorScheme，它带 NOTIFY，所以切完不用重启窗口。
    QStyleHints *hints = QGuiApplication::styleHints();
    switch (mode) {
    case 1:
        hints->setColorScheme(Qt::ColorScheme::Light);
        break;
    case 2:
        hints->setColorScheme(Qt::ColorScheme::Dark);
        break;
    default:
        hints->unsetColorScheme();
        break;
    }
}

void AppSession::loadPersistedSettings()
{
    m_themeMode = qBound(0, QSettings().value(QString::fromLatin1(kKeyThemeMode), 0).toInt(), 2);
    applyThemeMode(m_themeMode);

    // 路由默认表：只恢复认得出来的后端名。认不出来的（枚举改了、或存过别的字符串）
    // 一律留在内置默认上，不猜。
    QSettings settings;
    const QStringList platforms = knownPlatforms();
    for (const QString &platform : platforms) {
        const QString stored =
            settings.value(QString::fromLatin1(kKeyRoutePrefix) + platform).toString();
        if (stored.isEmpty())
            continue;
        if (const auto backend = backendIdForName(stored))
            m_service.setRouteDefault(platform, *backend);
    }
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

void AppSession::setSettingsNotice(const QString &notice)
{
    if (m_settingsNotice == notice && m_settingsNoticeTone == QLatin1StringView{"accent"})
        return;
    m_settingsNotice = notice;
    m_settingsNoticeTone = QStringLiteral("accent");
    emit settingsNoticeChanged();
}

void AppSession::setSettingsWarning(const QString &notice)
{
    if (m_settingsNotice == notice && m_settingsNoticeTone == QLatin1StringView{"severe"})
        return;
    m_settingsNotice = notice;
    m_settingsNoticeTone = QStringLiteral("severe");
    emit settingsNoticeChanged();
}

} // namespace octograb
