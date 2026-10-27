#include "fakebackendadapter.h"

#include <QDir>
#include <QFile>

namespace octograb {

FakeBackendAdapter::FakeBackendAdapter(BackendId id,
                                       QString acceptedHost,
                                       QString stagingDirectory,
                                       QObject *parent)
    : BackendAdapter(parent),
      m_id(id),
      m_acceptedHost(std::move(acceptedHost)),
      m_stagingDirectory(std::move(stagingDirectory)),
      m_provenance(id, true)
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

Provenance FakeBackendAdapter::provenanceFor(const QString &platform) const
{
    Q_UNUSED(platform);
    return m_provenance;
}

void FakeBackendAdapter::scriptResolution(QList<MediaEntry> entries)
{
    m_scriptedResolution = std::move(entries);
}

void FakeBackendAdapter::holdResolution(bool hold)
{
    m_holdResolution = hold;
}

void FakeBackendAdapter::scriptResolveFailure(QString reason)
{
    m_resolveFailureReason = std::move(reason);
}

void FakeBackendAdapter::scriptDownloadFailure(QString reason)
{
    m_downloadFailureReason = std::move(reason);
}

void FakeBackendAdapter::scriptProvenance(Provenance provenance)
{
    m_provenance = provenance;
}

const std::optional<TierSelection> &FakeBackendAdapter::lastRequestedTier() const
{
    return m_lastRequestedTier;
}

void FakeBackendAdapter::resolve(const QUrl &url)
{
    if (m_holdResolution)
        return;
    if (!m_resolveFailureReason.isEmpty()) {
        emit resolveFailed(ResolveFailure{url, m_resolveFailureReason});
        return;
    }
    emit resolved(url, m_scriptedResolution);
}

void FakeBackendAdapter::download(const MediaEntry &entry, const TierSelection &tier)
{
    m_lastRequestedTier = tier;

    if (!m_downloadFailureReason.isEmpty()) {
        emit downloadFailed(
            DownloadFailure{entry.platform, entry.contentId, m_downloadFailureReason});
        return;
    }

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

    emit downloadProgressed(DownloadProgress{
        entry.platform,
        entry.contentId,
        8,
        qint64{16},
        1024.0,
        1,
    });

    emit downloadCompleted(DownloadOutcome{
        entry.platform,
        entry.contentId,
        stagedFilePath,
        m_provenance,
    });
}

} // namespace octograb
