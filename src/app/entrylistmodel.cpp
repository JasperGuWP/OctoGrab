#include "entrylistmodel.h"

#include <array>
#include <cstddef>

#include <QSet>
#include <QStringView>
#include <QUrl>

#include <core/backendid.h>

namespace octograb {

namespace {

// 平台与内容 ID 拼成一个键。分隔符取换行：两者都不含它，拼起来才不会被
// ("a", "bc") 与 ("ab", "c") 撞成同一个键。
QString entryKey(const MediaEntry &entry)
{
    return entry.platform + QLatin1Char('\n') + entry.contentId;
}

struct CategoryChoice {
    QStringView label;
    EntryListModel::Category value;
};

// 顺序就是 tab 从左到右的顺序，也是 tab 下标。
constexpr std::array kCategoryChoices{
    CategoryChoice{u"全部", EntryListModel::Category::All},
    CategoryChoice{u"视频", EntryListModel::Category::Video},
    CategoryChoice{u"音频", EntryListModel::Category::Audio},
    CategoryChoice{u"已处理", EntryListModel::Category::Processed},
};

QString formatDuration(qint64 seconds)
{
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 remainder = seconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(remainder, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2").arg(minutes).arg(remainder, 2, 10, QLatin1Char('0'));
}

// 1024 进位，标签写 KB / MB / GB：下载器都这么显示，用户不按 SI 读这些数。
// 小数位按数量级收：1.2 GB 与 21.4 MB 的那一位是有信息的，232.5 MB 的 .5 是噪音。
QString formatBytes(qint64 bytes)
{
    static const QStringList units{
        QStringLiteral("B"),
        QStringLiteral("KB"),
        QStringLiteral("MB"),
        QStringLiteral("GB"),
        QStringLiteral("TB"),
    };

    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit + 1 < units.size()) {
        value /= 1024.0;
        ++unit;
    }

    const int precision = (unit == 0 || value >= 100.0) ? 0 : 1;
    return QStringLiteral("%1 %2").arg(value, 0, 'f', precision).arg(units.at(unit));
}

QString formatSpeed(double bytesPerSecond)
{
    return formatBytes(static_cast<qint64>(bytesPerSecond)) + QStringLiteral("/s");
}

} // namespace

// 出处那一格显示什么：入库了是既成事实，还没入库是「照当前选择将会由谁完成」。
// 两种情况走同一个返回值，界面上就不用分岔——区别只在于入库之后那一格不可点。
std::optional<Provenance> EntryListModel::displayedProvenance(const Row &row)
{
    if (row.entry.provenance)
        return row.entry.provenance;
    if (row.routeIndex < row.routes.size())
        return row.routes.at(row.routeIndex);
    return std::nullopt;
}

EntryListModel::EntryListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

QStringList EntryListModel::categoryLabels()
{
    QStringList labels;
    labels.reserve(static_cast<qsizetype>(kCategoryChoices.size()));
    for (const auto &choice : kCategoryChoices)
        labels.append(choice.label.toString());
    return labels;
}

std::optional<EntryListModel::Category> EntryListModel::categoryAt(int index)
{
    const auto position = static_cast<std::size_t>(index);
    if (index < 0 || position >= kCategoryChoices.size())
        return std::nullopt;
    return kCategoryChoices[position].value;
}

int EntryListModel::defaultCategoryIndex()
{
    // 表的第一行就是默认分类：打开应用先看见库里的全部条目。
    return 0;
}

int EntryListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_visible.size());
}

QHash<int, QByteArray> EntryListModel::roleNames() const
{
    return {
        {TitleRole, "title"},
        {AuthorRole, "author"},
        {DurationTextRole, "durationText"},
        {SizeTextRole, "sizeText"},
        {ResolutionTextRole, "resolutionText"},
        {ThumbnailUrlRole, "thumbnailUrl"},
        {DownloadStateRole, "downloadState"},
        {ProgressRole, "downloadProgress"},
        {SpeedTextRole, "speedText"},
        {BackendNameRole, "backendName"},
        {WatermarkFreeRole, "watermarkFree"},
        {LibraryPathRole, "libraryPath"},
        {BackendChoicesRole, "backendChoices"},
        {BackendChoiceIndexRole, "backendChoiceIndex"},
        {FailureReasonRole, "failureReason"},
    };
}

QVariant EntryListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
        return {};

    const Row &row = m_rows.at(m_visible.at(index.row()));
    const MediaEntry &entry = row.entry;

    switch (role) {
    case TitleRole:
        return entry.title;
    case AuthorRole:
        return entry.author;
    case DurationTextRole:
        return entry.durationSeconds ? formatDuration(*entry.durationSeconds) : QString();
    case SizeTextRole:
        return entry.sizeBytes ? formatBytes(*entry.sizeBytes) : QString();
    case ResolutionTextRole:
        return entry.resolutionHeight ? QStringLiteral("%1p").arg(*entry.resolutionHeight)
                                      : QString();
    case ThumbnailUrlRole:
        return entry.thumbnailUrl;
    case DownloadStateRole:
        return row.downloadState;
    case ProgressRole:
        return row.progress;
    case SpeedTextRole:
        return row.speedText;
    case BackendNameRole: {
        const auto provenance = displayedProvenance(row);
        return provenance ? backendName(provenance->backend) : QString();
    }
    case WatermarkFreeRole: {
        const auto provenance = displayedProvenance(row);
        return provenance ? provenance->watermarkFree : false;
    }
    case LibraryPathRole:
        return entry.libraryPath;
    case BackendChoicesRole: {
        // 只有一个候选就没有可选的，界面不出下拉。已入库的条目 routes 本来就是空的：
        // 出处是既成事实，不该看上去还能改。
        if (row.routes.size() < 2)
            return QStringList{};
        QStringList names;
        names.reserve(row.routes.size());
        for (const Provenance &route : row.routes)
            names.append(backendName(route.backend));
        return names;
    }
    case BackendChoiceIndexRole:
        return row.routeIndex;
    case FailureReasonRole:
        return row.failureReason;
    }
    return {};
}

void EntryListModel::sync(const QList<RoutedEntry> &resolvedEntries,
                          const QList<MediaEntry> &libraryEntries)
{
    // 后来的盖前来的：库条目带着出处与库路径，是同一个键上更完整的那一份。
    QList<QString> keys;
    QHash<QString, RoutedEntry> current;
    QSet<QString> inLibrary;
    for (const RoutedEntry &routed : resolvedEntries) {
        const QString key = entryKey(routed.entry);
        if (!current.contains(key))
            keys.append(key);
        current.insert(key, routed);
    }
    for (const MediaEntry &entry : libraryEntries) {
        const QString key = entryKey(entry);
        if (!current.contains(key))
            keys.append(key);
        // 库条目没有「能走哪些后端」：出处已经是既成事实，那一格不该看上去还能改。
        current.insert(key, RoutedEntry{entry, {}});
        inLibrary.insert(key);
    }

    QList<Row> rows;
    rows.reserve(keys.size());
    QSet<QString> carried;

    // 先按原顺序过一遍已有的行：新来的接在后面，老行不动。
    for (const Row &old : m_rows) {
        const QString key = entryKey(old.entry);
        carried.insert(key);

        if (const auto it = current.constFind(key); it != current.constEnd()) {
            Row row = old;
            // 覆盖记的是候选里的下标，而改路由默认表会把候选重排：按后端 id 把用户的选择
            // 搬到新顺序里去，否则一次改表会静默把他选的后端换成另一个。
            const std::optional<BackendId> chosen =
                old.routeIndex < old.routes.size()
                    ? std::optional{old.routes.at(old.routeIndex).backend}
                    : std::nullopt;
            row.entry = it->entry;
            row.routes = it->routes;
            row.routeIndex = 0;
            if (chosen) {
                for (int index = 0; index < row.routes.size(); ++index) {
                    if (row.routes.at(index).backend == *chosen) {
                        row.routeIndex = index;
                        break;
                    }
                }
            }
            if (inLibrary.contains(key)) {
                row.downloadState = stateLibrary;
                row.progress = -1.0;
                row.speedText.clear();
                row.failureReason.clear();
            }
            rows.append(std::move(row));
        } else if (old.downloadState == stateDownloading) {
            // 下载中的行即使这一次两份输入里都没有也要留着：用户中途粘了新链接会把解析结果
            // 换掉，而这一行的进度事件还在来，删了行进度就没地方显示。
            rows.append(old);
        }
    }

    for (const QString &key : keys) {
        if (carried.contains(key))
            continue;
        const RoutedEntry &routed = current.value(key);
        Row row;
        row.entry = routed.entry;
        row.routes = routed.routes;
        if (inLibrary.contains(key))
            row.downloadState = stateLibrary;
        rows.append(std::move(row));
    }

    beginResetModel();
    m_rows = std::move(rows);
    m_visible = visibleSourceRows();
    endResetModel();
}

void EntryListModel::setCategory(Category category)
{
    if (m_category == category)
        return;
    m_category = category;
    applyFilter();
}

void EntryListModel::setSearchText(const QString &text)
{
    // 首尾的空白不算搜索词：从别处粘一个词进来常常带着换行。
    const QString trimmed = text.trimmed();
    if (m_searchText == trimmed)
        return;
    m_searchText = trimmed;
    applyFilter();
}

bool EntryListModel::matches(const Row &row) const
{
    switch (m_category) {
    case Category::Video:
        if (row.entry.mediaType != MediaType::Video)
            return false;
        break;
    case Category::Audio:
        if (row.entry.mediaType != MediaType::Audio)
            return false;
        break;
    case Category::Processed:
        // 已处理 = 该内容 ID 已在媒体库里（CONTEXT.md），在行上就是「已经入库」这一态。
        if (row.downloadState != stateLibrary)
            return false;
        break;
    case Category::All:
        break;
    }

    if (m_searchText.isEmpty())
        return true;
    return row.entry.title.contains(m_searchText, Qt::CaseInsensitive)
           || row.entry.author.contains(m_searchText, Qt::CaseInsensitive);
}

void EntryListModel::applyFilter()
{
    beginResetModel();
    m_visible = visibleSourceRows();
    endResetModel();
}

QList<int> EntryListModel::visibleSourceRows() const
{
    QList<int> visible;
    visible.reserve(m_rows.size());
    for (int source = 0; source < m_rows.size(); ++source) {
        if (matches(m_rows.at(source)))
            visible.append(source);
    }
    return visible;
}

void EntryListModel::markDownloading(int row)
{
    if (row < 0 || row >= m_visible.size())
        return;

    const int source = m_visible.at(row);
    if (m_rows.at(source).downloadState == stateDownloading)
        return;

    Row &target = m_rows[source];
    target.downloadState = stateDownloading;
    target.progress = -1.0;
    target.speedText.clear();
    // 重试要把上一次的失败原因擦掉：它还挂着的话，行上会同时出现「下载中」与一句旧原因。
    target.failureReason.clear();

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

void EntryListModel::applyProgress(const DownloadProgress &progress)
{
    const int source = sourceRowFor(progress.platform, progress.contentId);
    if (source < 0)
        return;

    Row &target = m_rows[source];
    // 已入库的行不再接受进度：多格式合并时 finished 行之后还可能有迟到的进度。
    if (target.downloadState == stateLibrary)
        return;

    // 进度到达就意味着在下载，所以待下载态与失败态都直接提上来：假适配器是同步发进度的，
    // 事件会比 markDownloading 先到，只认 markDownloading 就会把那一次进度丢掉。
    target.downloadState = stateDownloading;
    target.failureReason.clear();
    target.progress = (progress.totalBytes && *progress.totalBytes > 0)
                          ? qBound(0.0,
                                   static_cast<qreal>(progress.downloadedBytes)
                                       / static_cast<qreal>(*progress.totalBytes),
                                   1.0)
                          : -1.0;
    target.speedText = progress.bytesPerSecond ? formatSpeed(*progress.bytesPerSecond) : QString();

    // 这一行被过滤掉了就不发通知：那个行号在界面上不存在，QML 拿到会去索引一个没有的行。
    // 状态已经记在 m_rows 里，换个分类回来时是对的。
    const int row = visibleRowFor(source);
    if (row < 0)
        return;

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

void EntryListModel::applyFailure(const DownloadFailure &failure)
{
    const int source = sourceRowFor(failure.platform, failure.contentId);
    if (source < 0)
        return;

    Row &target = m_rows[source];
    // 已经入库的行不再接受失败：回退成功之后再迟到的失败不该把一条好端端的库条目标红。
    if (target.downloadState == stateLibrary)
        return;

    target.downloadState = stateFailed;
    target.progress = -1.0;
    target.speedText.clear();
    target.failureReason = failure.reason;

    const int row = visibleRowFor(source);
    if (row < 0)
        return;

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

void EntryListModel::setBackendChoice(int row, int choice)
{
    if (row < 0 || row >= m_visible.size())
        return;

    Row &target = m_rows[m_visible.at(row)];
    if (choice < 0 || choice >= target.routes.size() || target.routeIndex == choice)
        return;

    target.routeIndex = choice;
    // 换后端就是换一句「将会拿到什么」，失败原因是上一个选择的后果，跟着清掉。
    target.failureReason.clear();
    if (target.downloadState == stateFailed)
        target.downloadState = statePending;

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

std::optional<BackendId> EntryListModel::backendChoiceAt(int row) const
{
    if (row < 0 || row >= m_visible.size())
        return std::nullopt;

    const Row &target = m_rows.at(m_visible.at(row));
    if (target.routeIndex >= target.routes.size())
        return std::nullopt;
    return target.routes.at(target.routeIndex).backend;
}

std::optional<MediaEntry> EntryListModel::entryAt(int row) const
{
    if (row < 0 || row >= m_visible.size())
        return std::nullopt;
    return m_rows.at(m_visible.at(row)).entry;
}

int EntryListModel::sourceRowFor(const QString &platform, const QString &contentId) const
{
    for (int source = 0; source < m_rows.size(); ++source) {
        const MediaEntry &entry = m_rows.at(source).entry;
        if (entry.platform == platform && entry.contentId == contentId)
            return source;
    }
    return -1;
}

int EntryListModel::visibleRowFor(int sourceRow) const
{
    return static_cast<int>(m_visible.indexOf(sourceRow));
}

} // namespace octograb
