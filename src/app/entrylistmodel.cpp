#include "entrylistmodel.h"

#include <QSet>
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

EntryListModel::EntryListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int EntryListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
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
    };
}

QVariant EntryListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};

    const Row &row = m_rows.at(index.row());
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
    case BackendNameRole:
        return entry.provenance ? backendName(entry.provenance->backend) : QString();
    case WatermarkFreeRole:
        return entry.provenance ? entry.provenance->watermarkFree : false;
    case LibraryPathRole:
        return entry.libraryPath;
    }
    return {};
}

void EntryListModel::sync(const QList<MediaEntry> &resolvedEntries,
                          const QList<MediaEntry> &libraryEntries)
{
    // 后来的盖前来的：库条目带着出处与库路径，是同一个键上更完整的那一份。
    QList<QString> keys;
    QHash<QString, MediaEntry> current;
    QSet<QString> inLibrary;
    for (const MediaEntry &entry : resolvedEntries) {
        const QString key = entryKey(entry);
        if (!current.contains(key))
            keys.append(key);
        current.insert(key, entry);
    }
    for (const MediaEntry &entry : libraryEntries) {
        const QString key = entryKey(entry);
        if (!current.contains(key))
            keys.append(key);
        current.insert(key, entry);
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
            row.entry = *it;
            if (inLibrary.contains(key)) {
                row.downloadState = stateLibrary;
                row.progress = -1.0;
                row.speedText.clear();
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
        Row row;
        row.entry = current.value(key);
        if (inLibrary.contains(key))
            row.downloadState = stateLibrary;
        rows.append(std::move(row));
    }

    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

void EntryListModel::markDownloading(int row)
{
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).downloadState == stateDownloading)
        return;

    m_rows[row].downloadState = stateDownloading;
    m_rows[row].progress = -1.0;
    m_rows[row].speedText.clear();
    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

void EntryListModel::applyProgress(const DownloadProgress &progress)
{
    const int row = rowFor(progress.platform, progress.contentId);
    if (row < 0)
        return;

    Row &target = m_rows[row];
    // 已入库的行不再接受进度：多格式合并时 finished 行之后还可能有迟到的进度。
    if (target.downloadState == stateLibrary)
        return;

    // 进度到达就意味着在下载，所以待下载态直接提上来：假适配器是同步发进度的，
    // 事件会比 markDownloading 先到，只认 markDownloading 就会把那一次进度丢掉。
    target.downloadState = stateDownloading;
    target.progress = (progress.totalBytes && *progress.totalBytes > 0)
                          ? qBound(0.0,
                                   static_cast<qreal>(progress.downloadedBytes)
                                       / static_cast<qreal>(*progress.totalBytes),
                                   1.0)
                          : -1.0;
    target.speedText = progress.bytesPerSecond ? formatSpeed(*progress.bytesPerSecond) : QString();

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

std::optional<MediaEntry> EntryListModel::entryAt(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return std::nullopt;
    return m_rows.at(row).entry;
}

int EntryListModel::rowFor(const QString &platform, const QString &contentId) const
{
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_rows.at(row).entry.platform == platform && m_rows.at(row).entry.contentId == contentId)
            return row;
    }
    return -1;
}

} // namespace octograb
