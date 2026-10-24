#include <core/medialibrary.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace octograb {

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

    const QString destination =
        libraryDirectory.absoluteFilePath(QFileInfo(stagedFilePath).fileName());
    if (!QFile::rename(stagedFilePath, destination))
        return std::nullopt;

    MediaEntry ingested = candidate;
    ingested.provenance = provenance;
    ingested.libraryPath = destination;
    m_entries.append(ingested);
    return ingested;
}

} // namespace octograb
