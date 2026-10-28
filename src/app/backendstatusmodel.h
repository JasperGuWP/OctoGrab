#pragma once

#include <optional>

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <core/backendid.h>
#include <core/douyinenvironment.h>
#include <core/provisioning.h>

namespace octograb {

// 设置页一张状态卡上会出现的全部内容。
//
// 三个后端的版本与可用性来自完全不同的地方：yt-dlp 与微信后端是托管副本，版本来自安装清单；
// douyin-downloader 是用户自备，版本从上游的 pyproject.toml 读，可用性是环境检测的结论。
// 这张结构体把三份输入压成界面能直接显示的形状，于是 QML 里不必再分支判断"这是哪一种后端"。
struct BackendCard {
    BackendId backend = BackendId::YtDlp;
    QString backendName;
    // 通用后端 / 专用后端是 CONTEXT.md 的词汇；代理后端取自 ADR-0002 的代理模式，
    // 不是我自己发明的第四种分类。
    QString kindLabel;
    QString versionText;
    // 下面这两组 key 是给 QML 挑颜色与挑按钮用的：界面认 key，不认中文文案，
    // 改文案不会改坏配色。
    QString stateKey;   // ready / missing / checking / downloading / installing / update / failed
    QString stateLabel;
    QString stateTone;  // success / severe / muted / accent
    QString detailText;
    // 这句 detail 是"出过事"的话（托管副本下载失败之类），要用 severe 色而不是 fg.muted。
    // 单独一个布尔而不是从 stateTone 推：生效副本可用、托管副本下载失败时，
    // 芯片说的是"可用"（success），而那句话仍然得是警告色——两件事同时为真。
    bool detailIsWarning = false;
    // 实际生效的那个路径。托管副本与用户覆盖可能不是同一个，卡上显示的是"现在会用它"。
    QString pathText;
    QString loginKey;   // ok / missing / broken / unknown / none
    QString loginLabel;
    // douyin 的逐项环境检测。别的后端没有这一层，列表为空时整段不显示。
    QVariantList checks;
    QStringList setupCommands;
    int percent = -1;
    bool canInstall = false;
    bool canUpdate = false;
    bool canLogin = false;
    bool canBrowse = false;
    bool canRecheck = false;
    // 下载/解包/探针在飞：按钮一律禁掉，文字换成进行时（ui.md：单点操作用按钮内联 loading）。
    bool busy = false;

    // 模型靠它决定哪一行真的变了。逐字段写一遍等于每次加字段都要记得改比较，
    // 忘了就是一条永远不发 dataChanged 的死卡。
    bool operator==(const BackendCard &) const = default;
};

// 三份输入 → 三张卡。纯函数：版本从哪来、什么时候说"可用"、哪个按钮该亮，
// 这些规则都能在没有界面的测试里断言（所以"那个文件在不在"由调用方查好了递进来，
// 函数自己不碰文件系统）。
//
// ytdlpPath 是**实际生效**的那个（设置项 / 环境变量 / 托管副本 / PATH 里挑出来的），
// ytdlpVersion 是问它 --version 问回来的。三者都可能为空，空了就整段省略，不显示"未知"。
QList<BackendCard> buildBackendCards(const QList<BackendSupply> &supplies,
                                     const DouyinEnvironment &douyin,
                                     const QString &ytdlpPath,
                                     const QString &ytdlpVersion,
                                     bool ytdlpAvailable);

// 三张卡的数据源。行序固定，与 buildBackendCards 返回的顺序一致。
class BackendStatusModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        BackendIdRole = Qt::UserRole + 1,
        BackendNameRole,
        KindLabelRole,
        VersionTextRole,
        StateKeyRole,
        StateLabelRole,
        StateToneRole,
        DetailTextRole,
        DetailWarningRole,
        PathTextRole,
        LoginKeyRole,
        LoginLabelRole,
        ChecksRole,
        SetupCommandsRole,
        PercentRole,
        CanInstallRole,
        CanUpdateRole,
        CanLoginRole,
        CanBrowseRole,
        CanRecheckRole,
        BusyRole,
    };

    explicit BackendStatusModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // 逐行比对再发 dataChanged：下载进度每来一次就重发整个模型的话，
    // 卡上的按钮会闪、焦点会丢。
    void sync(const QList<BackendCard> &cards);

    // 界面递上来的行号认后端。回调里一律用 BackendId，不用行号——
    // 行号会随卡片增减而指错人，后端 id 不会。
    std::optional<BackendId> backendAt(int row) const;

private:
    QList<BackendCard> m_cards;
};

} // namespace octograb
