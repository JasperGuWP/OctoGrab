#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <QtQml/qqmlregistration.h>

#include <core/applicationservice.h>
#include <core/douyinadapter.h>
#include <core/douyinenvironment.h>
#include <core/networktransfer.h>
#include <core/provisioning.h>
#include <core/wechatadapter.h>
#include <core/ytdlpadapter.h>

#include "backendstatusmodel.h"
#include "entrylistmodel.h"

class QProcess;

namespace octograb {

// QML 面前的那一层：把应用服务层的用户动作与媒体库状态翻译成属性、模型与可调用方法。
// 只有这一个类型链接 Qml——core 与两个模型都只依赖 QtCore，所以能在无 GUI 的测试里跑。
class AppSession : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QAbstractItemModel *entries READ entries CONSTANT)
    Q_PROPERTY(bool resolving READ resolving NOTIFY resolvingChanged)
    // 粘贴框下面那一行内联提示。ui.md：用户能就地修复的走内联，文案两句封顶。
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    // 设置页顶上那一行内联提示。与 notice 分开：那是粘贴框下面的，两页整窗替换，
    // 混用会让主屏留下的一句话跑到设置页上来。
    Q_PROPERTY(QString settingsNotice READ settingsNotice NOTIFY settingsNoticeChanged)
    // accent = 一句进展/确认，severe = 这句是失败、要用户动手。同一行文字两种颜色，
    // 所以色调单独一个属性，不靠 QML 猜内容。
    Q_PROPERTY(QString settingsNoticeTone READ settingsNoticeTone NOTIFY settingsNoticeChanged)
    Q_PROPERTY(QStringList mediaTypeLabels READ mediaTypeLabels CONSTANT)
    Q_PROPERTY(QStringList qualityTierLabels READ qualityTierLabels CONSTANT)
    Q_PROPERTY(int defaultMediaTypeIndex READ defaultMediaTypeIndex CONSTANT)
    Q_PROPERTY(int defaultQualityTierIndex READ defaultQualityTierIndex CONSTANT)
    // 媒体库的分类 tabs 与搜索（票 03）。过滤本身发生在模型里，这一层只递下标与文本：
    // 界面认下标、核心认枚举，两者的翻译表在 EntryListModel 里，改一边不会漏另一边。
    Q_PROPERTY(QStringList categoryLabels READ categoryLabels CONSTANT)
    Q_PROPERTY(int categoryIndex READ categoryIndex NOTIFY categoryIndexChanged)
    Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged)

    // ---- 批量勾选（票 05）----

    // 批量操作条上的四个读数。全选那颗勾选框是三态的，所以「全勾了」与「勾了一些」
    // 分成两个布尔给界面，让它自己拼 checkState——传一个 0/1/2 的下标过去，
    // 界面上就得再抄一份「哪个数字是哪个态」的对照表。
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(bool allVisibleSelected READ allVisibleSelected NOTIFY selectionChanged)
    Q_PROPERTY(bool someVisibleSelected READ someVisibleSelected NOTIFY selectionChanged)
    // 一行可勾的都没有（整个列表都是库条目）时整条批量条不出现：
    // 一条永远点不动的操作条只是在占地方。
    Q_PROPERTY(bool selectionBarVisible READ selectionBarVisible NOTIFY selectionChanged)

    // ---- 设置页（票 07）----

    Q_PROPERTY(QAbstractItemModel *backendCards READ backendCards CONSTANT)
    // 生效的那个 yt-dlp：设置项 → 环境变量 → 托管副本 → PATH，第一个非空的赢。
    Q_PROPERTY(QString ytdlpPath READ ytdlpPath NOTIFY backendsChanged)
    Q_PROPERTY(bool ytdlpReady READ ytdlpReady NOTIFY backendsChanged)
    // 设置项里填的那个覆盖值本身。与 ytdlpPath 分开是因为两者常常不是同一个：
    // 输入框要显示用户填的，状态卡要显示实际会用的。
    Q_PROPERTY(QString ytdlpOverride READ ytdlpOverride NOTIFY backendsChanged)
    Q_PROPERTY(QString douyinDirectory READ douyinDirectory NOTIFY backendsChanged)
    Q_PROPERTY(QString libraryDirectory READ libraryDirectory NOTIFY libraryDirectoryChanged)
    // 托管后端的根目录。界面上只读显示：它不是设置项（那是"统一后端根目录"那个决定，
    // 推迟到 v0.1 的规划票之后），但用户有权知道东西下载到哪去了。
    Q_PROPERTY(QString backendRoot READ backendRoot CONSTANT)
    Q_PROPERTY(QStringList themeModeLabels READ themeModeLabels CONSTANT)
    Q_PROPERTY(int themeMode READ themeMode NOTIFY themeModeChanged)
    Q_PROPERTY(QVariantList routeTable READ routeTable NOTIFY routeTableChanged)
    // 首次运行的下载确认。从上游拉可执行文件并运行它，是 ui.md「需要确认的走对话框」那一档。
    Q_PROPERTY(bool provisioningOfferVisible READ provisioningOfferVisible
                   NOTIFY provisioningOfferChanged)
    Q_PROPERTY(QString provisioningOfferText READ provisioningOfferText CONSTANT)

    // ---- 微信代理（票 08）----

    // 工具条右端那颗常驻芯片要的三样（ui.md 屏幕骨架 7）。key 给 QML 挑颜色与挑文案，
    // label 与 tone 由 backendstatusmodel 里那张共用的表给——状态卡上那一行用的是同一份，
    // 两边不会一个说"运行中"、另一个说"代理已启动"。
    Q_PROPERTY(QString proxyStateLabel READ proxyStateLabel NOTIFY proxyStateChanged)
    Q_PROPERTY(QString proxyStateTone READ proxyStateTone NOTIFY proxyStateChanged)

public:
    explicit AppSession(QObject *parent = nullptr);

    QAbstractItemModel *entries();
    bool resolving() const;
    QString notice() const;
    QString settingsNotice() const;
    QString settingsNoticeTone() const;
    QStringList mediaTypeLabels() const;
    QStringList qualityTierLabels() const;
    int defaultMediaTypeIndex() const;
    int defaultQualityTierIndex() const;
    QStringList categoryLabels() const;
    int categoryIndex() const;
    QString searchText() const;
    int selectedCount() const;
    bool allVisibleSelected() const;
    bool someVisibleSelected() const;
    bool selectionBarVisible() const;

    QAbstractItemModel *backendCards();
    QString ytdlpPath() const;
    bool ytdlpReady() const;
    QString ytdlpOverride() const;
    QString douyinDirectory() const;
    QString libraryDirectory() const;
    QString backendRoot() const;
    QStringList themeModeLabels() const;
    int themeMode() const;
    QVariantList routeTable() const;
    bool provisioningOfferVisible() const;
    QString provisioningOfferText() const;
    QString proxyStateLabel() const;
    QString proxyStateTone() const;

    // 第一屏的两个用户动作。返回 false 时 notice 里有一句能直接显示的话。
    Q_INVOKABLE bool resolveUrl(const QString &pastedText);
    Q_INVOKABLE bool download(int row, int mediaTypeIndex, int qualityTierIndex);

    // 批量（票 05）：勾选、全选与「下载所选」。
    // 档位与类型取的还是工具条上那两个下拉——批量不是另一套参数，是同一个选择用在一批上。
    Q_INVOKABLE void toggleSelected(int row, bool selected);
    Q_INVOKABLE void setAllSelected(bool selected);
    Q_INVOKABLE bool downloadSelected(int mediaTypeIndex, int qualityTierIndex);

    // 覆盖：用户在出处那一格换选了后端（ui.md 屏幕骨架 2）。下标是那一行的 backendChoices
    // 里的位置，界面只递下标、不递后端名——名字是显示用的，认后端要靠 id。
    Q_INVOKABLE void setBackendChoice(int row, int choice);

    // 媒体库的浏览与操作（票 03）。
    Q_INVOKABLE void setCategoryIndex(int index);
    Q_INVOKABLE void setSearchText(const QString &text);
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE void openContainingFolder(int row);
    // 删除是破坏性动作，确认对话框在界面上（ui.md：需要确认的走对话框）；
    // 能走到这里就是已经确认过了。认条目用库路径而不是行号：对话框开着的时候
    // 模型可能重排，行号会指错人。删不掉时返回 false 并在 notice 里说一句。
    Q_INVOKABLE bool removeEntry(const QString &libraryPath);

    // ---- 设置页的动作 ----

    // row 一律是状态卡模型里的行号，认后端靠它换出来的 BackendId，不把 id 穿过 QML 边界。
    Q_INVOKABLE void installBackend(int row);
    Q_INVOKABLE void checkForBackendUpdates();
    Q_INVOKABLE void recheckBackend(int row);
    Q_INVOKABLE void startDouyinCookieLogin();
    Q_INVOKABLE void setYtdlpOverride(const QString &path);
    Q_INVOKABLE void setDouyinDirectory(const QString &path);
    Q_INVOKABLE void setLibraryDirectory(const QString &path);
    Q_INVOKABLE void setThemeMode(int mode);
    Q_INVOKABLE void setRouteDefault(int row, int choice);
    Q_INVOKABLE void acceptProvisioningOffer();
    Q_INVOKABLE void declineProvisioningOffer();
    // 缺失项那几行命令是给人复制到终端里去的，所以给一个一键复制。
    Q_INVOKABLE void copyText(const QString &text);

    // ---- 微信代理的起停（票 08）----

    // 启动前的确认对话框在界面上（ui.md：需要确认的走对话框——提权与改系统代理都在这一档），
    // 能走到这里就是已经确认过了。两个动作都是异步的，结果由 proxyStateChanged 报。
    Q_INVOKABLE void startWeChatProxy();
    Q_INVOKABLE void stopWeChatProxy();

signals:
    void resolvingChanged();
    void noticeChanged();
    void settingsNoticeChanged();
    void categoryIndexChanged();
    void searchTextChanged();
    // 转发模型的 selectionChanged：QML 绑的是这一层的属性，模型自己不发通知给它。
    void selectionChanged();
    void backendsChanged();
    void libraryDirectoryChanged();
    void themeModeChanged();
    void routeTableChanged();
    void provisioningOfferChanged();
    // 登录终端已经拉起来了。界面上给一句提示，因为那个窗口不归本程序管、
    // 什么时候登录完只有人知道。
    void cookieLoginStarted();
    void proxyStateChanged();

private:
    void syncModel();
    void setNotice(const QString &notice);
    void setSettingsNotice(const QString &notice);
    void setSettingsWarning(const QString &notice);

    // 供给与环境检测的结论变了之后，重算三张卡与两个适配器的接线。
    void refreshBackends();
    void refreshBackendCards();
    void refreshDouyinEnvironment();
    void probeYtdlpVersion();
    // 生效的 yt-dlp 路径。全项目只有这一处推导它，取值顺序的理由写在那里。
    QString resolveYtdlpPath() const;
    void applyThemeMode(int mode);
    void loadPersistedSettings();
    bool ytdlpFileAvailable() const;

    QString m_ytdlpPath;
    QString m_ytdlpOverride;
    QString m_ytdlpVersion;
    QString m_douyinDirectory;
    int m_themeMode = 0;
    bool m_provisioningOfferVisible = false;

    NetworkTransfer m_transfer;
    BackendProvisioner m_provisioner;
    DouyinEnvironment m_douyinEnvironment;
    DouyinEnvironmentProbe m_probe;
    // 探针是为哪个目录跑的。它在飞的时候用户可能换目录，那时回来的结论说的已经是上一个目录。
    QString m_probeDirectory;
    YtDlpAdapter m_adapter;
    DouyinAdapter m_douyinAdapter;
    // 微信后端不是 BackendAdapter（它没有 URL 入口），走服务层另一个注入点。
    // 构造时给的是空的可执行文件路径：托管副本要等供给那边扫过磁盘才知道在哪儿，
    // refreshBackends() 会把真值填进去。
    WeChatAdapter m_wechat;
    ApplicationService m_service;
    EntryListModel m_model;
    BackendStatusModel m_backendCards;
    QProcess *m_versionProbe = nullptr;
    QString m_notice;
    QString m_settingsNotice;
    // 上一次代理启动失败时顶上去的那句。记着它才分得清"设置页顶上这句是代理的失败原因"
    // 与"别的操作留下的提示"，后者不该被代理的重试成功清掉。
    QString m_proxyFailureNotice;
    QString m_settingsNoticeTone = QStringLiteral("accent");
    int m_categoryIndex = EntryListModel::defaultCategoryIndex();
    QString m_searchText;
};

} // namespace octograb
