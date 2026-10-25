#include <core/medialibrary.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace octograb {

namespace {

// 主名各段的长度上限。平台与内容 ID 是去重键的两半，任何情况下都不截；
// 超出总上限的部分从标题上砍，作者先截到 40 免得它把标题的预算吃光。
constexpr int kMaxTitleLength = 80;
constexpr int kMaxAuthorLength = 40;
constexpr int kMaxBaseNameLength = 150;

const QString kSidecarSuffix = QStringLiteral("json");

// Windows 会静默吃掉文件名末尾的点与空格，留着就会与 sidecar 的主名对不上。
void stripTrailingDotsAndSpaces(QString &text)
{
    while (!text.isEmpty() && (text.endsWith(u'.') || text.endsWith(u' ')))
        text.chop(1);
}

QString sanitizeComponent(const QString &component)
{
    QString text = component;
    // 非法字符换成空格而不是删掉：删掉会把「标题: 副标题」粘成「标题副标题」。
    for (QChar &character : text) {
        if (character.unicode() < 0x20 || QStringLiteral("<>:\"/\\|?*").contains(character))
            character = u' ';
    }
    text = text.simplified();
    stripTrailingDotsAndSpaces(text);
    return text;
}

QString truncateComponent(const QString &component, int maxLength)
{
    if (component.size() <= maxLength)
        return component;
    QString text = component;
    text.truncate(maxLength);
    stripTrailingDotsAndSpaces(text);
    return text;
}

// 库目录里的统一命名模板：[平台] 作者 - 标题 [内容ID]。
// 作者缺失时连同分隔符整段省略——分隔符只在两侧都有值时存在。
// reservedLength 是给撞名后缀 " (2)" 预留的位置：后缀是截断之后才接上去的，
// 不预留就会把主名顶出总上限。
QString libraryBaseName(const MediaEntry &entry, int reservedLength = 0)
{
    const QString prefix = QStringLiteral("[%1] ").arg(sanitizeComponent(entry.platform));
    const QString suffix = QStringLiteral(" [%1]").arg(sanitizeComponent(entry.contentId));
    const QString author =
        truncateComponent(sanitizeComponent(entry.author), kMaxAuthorLength);
    const QString title = truncateComponent(sanitizeComponent(entry.title), kMaxTitleLength);

    QString middle;
    if (!author.isEmpty() && !title.isEmpty())
        middle = author + QStringLiteral(" - ") + title;
    else
        middle = author.isEmpty() ? title : author;

    const int middleBudget =
        qMax(0, kMaxBaseNameLength - prefix.size() - suffix.size() - reservedLength);
    return prefix + truncateComponent(middle, middleBudget) + suffix;
}

QString fileNameFor(const QString &stem, const QString &suffix)
{
    return suffix.isEmpty() ? stem : stem + u'.' + suffix;
}

// 库目录可能在另一块盘上（用户要把素材放到大容量盘），而 QFile::rename 跨卷会失败。
bool moveFile(const QString &from, const QString &to)
{
    if (QFile::rename(from, to))
        return true;
    if (!QFile::copy(from, to))
        return false;
    return QFile::remove(from);
}

bool writeSidecar(const QString &sidecarPath,
                  const MediaEntry &entry,
                  const Provenance &provenance,
                  const QString &mediaFileName)
{
    QJsonObject sidecar;
    sidecar.insert(QStringLiteral("platform"), entry.platform);
    sidecar.insert(QStringLiteral("contentId"), entry.contentId);
    sidecar.insert(QStringLiteral("title"), entry.title);
    sidecar.insert(QStringLiteral("sourceUrl"), entry.sourceUrl.toString());
    // 缩略图地址跟着一起存：票 03 只靠扫描库目录重建索引，不存就重建不出条目行的图。
    if (entry.thumbnailUrl.isValid())
        sidecar.insert(QStringLiteral("thumbnailUrl"), entry.thumbnailUrl.toString());
    sidecar.insert(QStringLiteral("mediaType"), mediaTypeName(entry.mediaType));
    // 媒体文件名单独存一份：sidecar 与媒体文件同主名但不同扩展名，
    // 只靠 sidecar 自己的名字推不出媒体文件叫什么。
    sidecar.insert(QStringLiteral("fileName"), mediaFileName);
    if (!entry.author.isEmpty())
        sidecar.insert(QStringLiteral("author"), entry.author);
    if (entry.durationSeconds.has_value())
        sidecar.insert(QStringLiteral("durationSeconds"), *entry.durationSeconds);
    if (entry.sizeBytes.has_value())
        sidecar.insert(QStringLiteral("sizeBytes"), *entry.sizeBytes);
    if (entry.resolutionHeight.has_value())
        sidecar.insert(QStringLiteral("resolutionHeight"), *entry.resolutionHeight);
    if (entry.uploadDate.has_value())
        sidecar.insert(QStringLiteral("uploadDate"), entry.uploadDate->toString(Qt::ISODate));

    QJsonObject provenanceObject;
    provenanceObject.insert(QStringLiteral("backend"), backendName(provenance.backend));
    provenanceObject.insert(QStringLiteral("watermarkFree"), provenance.watermarkFree);
    sidecar.insert(QStringLiteral("provenance"), provenanceObject);

    // 缺的字段整段省略，不写 null：读回来的时候「没有这个键」就是「后端没报」。
    QSaveFile file(sidecarPath);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(sidecar).toJson(QJsonDocument::Indented));
    return file.commit();
}

} // namespace

MediaLibrary::MediaLibrary(QString libraryDirectory)
    : m_libraryDirectory(std::move(libraryDirectory))
{
}

const QString &MediaLibrary::directory() const
{
    return m_libraryDirectory;
}

const QList<MediaEntry> &MediaLibrary::entries() const
{
    return m_entries;
}

std::optional<MediaEntry> MediaLibrary::ingest(const MediaEntry &candidate,
                                               const QString &stagedFilePath,
                                               const Provenance &provenance)
{
    QDir libraryDirectory(m_libraryDirectory);
    if (!libraryDirectory.mkpath(QStringLiteral(".")))
        return std::nullopt;

    const QString suffix = QFileInfo(stagedFilePath).suffix();

    // 同一条内容的无水印与带水印版本共存为两条条目，所以撞名是正常情况而不是错误：
    // 顺延到第一个没被占用的主名。媒体文件与 sidecar 任一存在都算占用，否则会静默覆盖元数据。
    const auto isOccupied = [&](const QString &stem) {
        return libraryDirectory.exists(fileNameFor(stem, suffix))
               || libraryDirectory.exists(fileNameFor(stem, kSidecarSuffix));
    };
    QString stem = libraryBaseName(candidate);
    for (int counter = 2; isOccupied(stem); ++counter) {
        const QString tail = QStringLiteral(" (%1)").arg(counter);
        stem = libraryBaseName(candidate, tail.size()) + tail;
    }

    const QString mediaFileName = fileNameFor(stem, suffix);
    const QString destination = libraryDirectory.absoluteFilePath(mediaFileName);
    if (!moveFile(stagedFilePath, destination))
        return std::nullopt;

    const QString sidecarPath =
        libraryDirectory.absoluteFilePath(fileNameFor(stem, kSidecarSuffix));
    if (!writeSidecar(sidecarPath, candidate, provenance, mediaFileName)) {
        // 没有 sidecar 的媒体文件在库里等于不存在（票 03 不索引它），
        // 留一个索引不到的文件比整个入库失败更难查，所以退回。
        QFile::remove(destination);
        return std::nullopt;
    }

    MediaEntry ingested = candidate;
    ingested.provenance = provenance;
    ingested.libraryPath = destination;
    m_entries.append(ingested);
    return ingested;
}

} // namespace octograb
