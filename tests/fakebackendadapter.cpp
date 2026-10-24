#include "fakebackendadapter.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace octograb {

FakeBackendAdapter::FakeBackendAdapter(BackendId id,
                                       QString acceptedHost,
                                       QString stagingDirectory,
                                       QObject *parent)
    : BackendAdapter(parent),
      m_id(id),
      m_acceptedHost(std::move(acceptedHost)),
      m_stagingDirectory(std::move(stagingDirectory))
{
}

BackendId FakeBackendAdapter::id() const
{
    return m_id;
}

bool FakeBackendAdapter::accepts(const QUrl &url) const
{
    return url.host() == m_acceptedHost;
}

void FakeBackendAdapter::scriptResolution(QList<MediaEntry> entries)
{
    m_scriptedResolution = std::move(entries);
}

void FakeBackendAdapter::resolve(const QUrl &url)
{
    Q_UNUSED(url);
    emit resolved(m_scriptedResolution);
}

void FakeBackendAdapter::download(const MediaEntry &entry)
{
    QDir staging(m_stagingDirectory);
    if (!staging.mkpath(QStringLiteral(".")))
        return;

    const QString stagedFilePath =
        staging.absoluteFilePath(entry.contentId + QStringLiteral(".mp4"));

    QFile staged(stagedFilePath);
    if (!staged.open(QIODevice::WriteOnly))
        return;
    staged.write("fake media bytes");
    staged.close();

    emit downloadCompleted(DownloadOutcome{
        entry.platform,
        entry.contentId,
        stagedFilePath,
        Provenance{m_id, m_watermarkFree},
    });
}

} // namespace octograb
