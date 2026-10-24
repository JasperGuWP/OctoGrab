#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>

#include <QtTest>

#include <core/applicationservice.h>
#include <core/backendid.h>
#include <core/medialibrary.h>

#include "fakebackendadapter.h"

using namespace octograb;

namespace {

const QUrl kYouTubeUrl{QStringLiteral("https://www.youtube.com/watch?v=dQw4w9WgXcQ")};
const QString kYouTubeHost = QStringLiteral("www.youtube.com");
const QString kPlatform = QStringLiteral("youtube");
const QString kContentId = QStringLiteral("dQw4w9WgXcQ");
const QString kTitle = QStringLiteral("Rick Astley - Never Gonna Give You Up");

MediaEntry youTubeCandidate()
{
    return MediaEntry{
        .platform = kPlatform,
        .contentId = kContentId,
        .title = kTitle,
        .sourceUrl = kYouTubeUrl,
    };
}

} // namespace

class TstApplicationService : public QObject
{
    Q_OBJECT

private slots:
    void resolvedEntryIsIngestedIntoLibraryWithProvenance();
    void urlNoAdapterAcceptsIsRejected();
};

// 主接缝端到端：假适配器发出解析与完成事件后，媒体库状态与条目记录符合断言。
void TstApplicationService::resolvedEntryIsIngestedIntoLibraryWithProvenance()
{
    QTemporaryDir libraryDir;
    QTemporaryDir stagingDir;
    QVERIFY(libraryDir.isValid());
    QVERIFY(stagingDir.isValid());

    ApplicationService service{MediaLibrary{libraryDir.path()}};
    FakeBackendAdapter ytDlp{BackendId::YtDlp, kYouTubeHost, stagingDir.path()};
    ytDlp.scriptResolution({youTubeCandidate()});
    service.addAdapter(&ytDlp);

    QVERIFY(service.resolveUrl(kYouTubeUrl));
    QCOMPARE(service.resolvedEntries().size(), qsizetype{1});
    QVERIFY(service.library().entries().isEmpty());

    const QSignalSpy libraryChanged{&service, &ApplicationService::libraryChanged};
    QVERIFY(service.download(service.resolvedEntries().first()));
    QCOMPARE(libraryChanged.size(), 1);

    QCOMPARE(service.library().entries().size(), qsizetype{1});
    const MediaEntry ingested = service.library().entries().first();
    QCOMPARE(ingested.platform, kPlatform);
    QCOMPARE(ingested.contentId, kContentId);
    QCOMPARE(ingested.title, kTitle);

    QVERIFY(ingested.provenance.has_value());
    QCOMPARE(ingested.provenance->backend, BackendId::YtDlp);
    QCOMPARE(ingested.provenance->watermarkFree, true);

    const QString stagedFilePath =
        QDir(stagingDir.path()).absoluteFilePath(kContentId + QStringLiteral(".mp4"));
    QVERIFY(QFileInfo::exists(ingested.libraryPath));
    QCOMPARE(QFileInfo(ingested.libraryPath).absolutePath(),
             QDir(libraryDir.path()).absolutePath());
    QVERIFY(!QFileInfo::exists(stagedFilePath));
}

void TstApplicationService::urlNoAdapterAcceptsIsRejected()
{
    QTemporaryDir libraryDir;
    QTemporaryDir stagingDir;
    QVERIFY(libraryDir.isValid());
    QVERIFY(stagingDir.isValid());

    ApplicationService service{MediaLibrary{libraryDir.path()}};
    FakeBackendAdapter douyin{BackendId::DouyinDownloader,
                              QStringLiteral("www.douyin.com"),
                              stagingDir.path()};
    service.addAdapter(&douyin);

    const QUrl weChatUrl{QStringLiteral("https://channels.weixin.qq.com/x/abc123")};
    QCOMPARE(service.resolveUrl(weChatUrl), false);
    QVERIFY(service.resolvedEntries().isEmpty());
    QVERIFY(service.library().entries().isEmpty());
}

QTEST_GUILESS_MAIN(TstApplicationService)

#include "tst_applicationservice.moc"
