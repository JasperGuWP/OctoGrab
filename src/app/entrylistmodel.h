#pragma once

#include <optional>

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QStringList>
#include <QVariant>

#include <core/backendadapter.h>
#include <core/mediaentry.h>
#include <core/routedentry.h>

namespace octograb {

// 通栏列表的行集合。ui.md 屏幕骨架 4：下载中的条目就在库列表里，不存在第二个
// 常驻列表——所以行是「解析结果 ∪ 库条目」，键为平台 + 内容 ID，顺序按首次出现，之后不乱跳
// （行号会跳的列表点不准）。
//
// 分类与搜索在这一层过滤：界面上看得见的是过滤后的行，递进来的行号也是过滤后的行号。
//
// 这一层只依赖 QtCore：QML_ELEMENT 不在这里（在 AppSession），所以无 GUI 的测试能直接跑；
// 界面通过 QAbstractItemModel* 用它，不需要注册类型。
class EntryListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    // 角色名就是 QML 里 model.xxx 的名字。文本类角色一律返回已排好的显示字符串
    // （"3:33"、"21.4 MB"、"2160p"），没有值时返回空串——界面按「缺字段整段省略」拼分隔符。
    enum Role {
        TitleRole = Qt::UserRole + 1,
        AuthorRole,
        DurationTextRole,
        SizeTextRole,
        ResolutionTextRole,
        ThumbnailUrlRole,
        DownloadStateRole,
        ProgressRole,
        SpeedTextRole,
        BackendNameRole,
        WatermarkFreeRole,
        LibraryPathRole,
        // 出处那一格在还没入库时是「照当前选择将会由谁完成」，用户可以在候选里换选（覆盖）。
        // backendChoices 为空就是没有可选的：已入库（出处是既成事实）或只有一个后端接这条链接。
        BackendChoicesRole,
        BackendChoiceIndexRole,
        FailureReasonRole,
    };

    // downloadState 的四个取值。字符串而不是枚举：跨到 QML 那边枚举要注册类型，
    // 字符串不用，而这一层本来就是给界面读的。
    static inline const QString statePending = QStringLiteral("pending");
    static inline const QString stateDownloading = QStringLiteral("downloading");
    static inline const QString stateLibrary = QStringLiteral("library");
    // 回退穷尽之后的失败态。它与「取消」不是一回事（ui.md：取消不是失败，不标红），
    // 也与下载中不是一回事——票 02 留下的「失败行永远停在下载中」就是这个态补上的。
    static inline const QString stateFailed = QStringLiteral("failed");

    // 分类 tabs。播放列表与频道在 v0.1 没有数据源（合集信息要等票 05 才进 sidecar），
    // 所以这里没有它们：做出来就是两个永远为空的分类。
    enum class Category {
        All,
        Video,
        Audio,
        Processed,
    };

    // tab 的显示名与「下标 → 分类」出自同一张表，两边不可能跑偏（与 tierchoices 同一个做法）。
    static QStringList categoryLabels();
    static std::optional<Category> categoryAt(int index);
    static int defaultCategoryIndex();

    explicit EntryListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // 两份输入一起同步：解析结果与库条目。同一个键在两边都有时以库那边为准——
    // 出处与库路径只有入库后才有值，而「能走哪些后端」也只有入库前才有意义。
    void sync(const QList<RoutedEntry> &resolvedEntries, const QList<MediaEntry> &libraryEntries);

    // 过滤条件，两者叠加：先按分类筛，再按搜索词筛。搜索按标题与作者，大小写不算。
    void setCategory(Category category);
    void setSearchText(const QString &text);

    // 用户点了下载：进度事件还没来之前，行上就得先是下载态，否则还能再点一次。
    void markDownloading(int row);
    void applyProgress(const DownloadProgress &progress);
    // 回退穷尽之后的失败：行上留着原因，用户能就地看懂并再试一次（ui.md 反馈三级：内联）。
    void applyFailure(const DownloadFailure &failure);

    // 用户在出处那一格换选了后端（覆盖）。换选会清掉上一次的失败原因：那是上一个选择的后果。
    void setBackendChoice(int row, int choice);
    // 这一行现在选中的后端。没有候选（已入库、或只有一个后端接这条链接）时返回 std::nullopt，
    // 那时由服务层按路由表自己决定。
    std::optional<BackendId> backendChoiceAt(int row) const;

    // 下载、播放、打开位置、删除要的都是完整条目（服务层按 sourceUrl 重新路由、
    // 库按 libraryPath 认条目），界面只递行号。
    std::optional<MediaEntry> entryAt(int row) const;

private:
    struct Row {
        MediaEntry entry;
        // 还没入库时这一条能走哪些后端、各自会报什么出处；入库之后清空，出处从 entry 里读。
        QList<Provenance> routes;
        int routeIndex = 0;
        QString downloadState = statePending;
        // <0 表示没有可显示的进度：分片与流式格式报不出总大小。
        // 这时缩略图下沿的 overlay 整条不画，行上只剩速度文字一个反馈。
        qreal progress = -1.0;
        QString speedText;
        QString failureReason;
    };

    bool matches(const Row &row) const;
    QList<int> visibleSourceRows() const;
    void applyFilter();
    int sourceRowFor(const QString &platform, const QString &contentId) const;
    int visibleRowFor(int sourceRow) const;
    static std::optional<Provenance> displayedProvenance(const Row &row);

    QList<Row> m_rows;
    // 暴露给界面的行，值是 m_rows 的下标。被过滤掉的行仍然留在 m_rows 里：
    // 它的进度事件还在来，换个分类回来时状态得是对的。
    QList<int> m_visible;
    Category m_category = Category::All;
    QString m_searchText;
};

} // namespace octograb
