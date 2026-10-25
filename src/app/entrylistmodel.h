#pragma once

#include <optional>

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QVariant>

#include <core/backendadapter.h>
#include <core/mediaentry.h>

namespace octograb {

// 第一屏那一个通栏列表的行集合。ui.md 屏幕骨架 4：下载中的条目就在库列表里，不存在第二个
// 常驻列表——所以行是「解析结果 ∪ 库条目」，键为平台 + 内容 ID，顺序按首次出现，之后不乱跳
// （行号会跳的列表点不准）。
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
    };

    // downloadState 的三个取值。字符串而不是枚举：跨到 QML 那边枚举要注册类型，
    // 字符串不用，而这一层本来就是给界面读的。
    static inline const QString statePending = QStringLiteral("pending");
    static inline const QString stateDownloading = QStringLiteral("downloading");
    static inline const QString stateLibrary = QStringLiteral("library");

    explicit EntryListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // 两份输入一起同步：解析结果与库条目。同一个键在两边都有时以库那边为准——
    // 出处与库路径只有入库后才有值。
    void sync(const QList<MediaEntry> &resolvedEntries, const QList<MediaEntry> &libraryEntries);

    // 用户点了下载：进度事件还没来之前，行上就得先是下载态，否则还能再点一次。
    void markDownloading(int row);
    void applyProgress(const DownloadProgress &progress);

    // 下载要的是完整条目（服务层按 sourceUrl 重新路由），界面只递行号。
    std::optional<MediaEntry> entryAt(int row) const;

private:
    struct Row {
        MediaEntry entry;
        QString downloadState = statePending;
        // <0 表示没有可显示的进度：分片与流式格式报不出总大小。
        // 这时缩略图下沿的 overlay 整条不画，行上只剩速度文字一个反馈。
        qreal progress = -1.0;
        QString speedText;
    };

    int rowFor(const QString &platform, const QString &contentId) const;

    QList<Row> m_rows;
};

} // namespace octograb
