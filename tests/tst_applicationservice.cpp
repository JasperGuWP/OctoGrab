#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariant>

#include <QtTest>

#include <core/applicationservice.h>
#include <core/backendid.h>
#include <core/medialibrary.h>
#include <core/tier.h>

#include "fakebackendadapter.h"

using namespace octograb;

namespace {

const QUrl kYouTubeUrl{QStringLiteral("https://www.youtube.com/watch?v=dQw4w9WgXcQ")};
const QUrl kOtherYouTubeUrl{QStringLiteral("https://www.youtube.com/watch?v=jNQXAC9IVRw")};
const QString kYouTubeHost = QStringLiteral("www.youtube.com");
const QString kPlatform = QStringLiteral("youtube");
const QString kContentId = QStringLiteral("dQw4w9WgXcQ");
const QString kAuthor = QStringLiteral("Rick Astley");
const QString kTitle = QStringLiteral("Never Gonna Give You Up");

MediaEntry candidate(const QString &title = kTitle,
                     const QString &author = kAuthor,
                     const QString &contentId = kContentId,
                     const QUrl &sourceUrl = kYouTubeUrl)
{
    return MediaEntry{
        .platform = kPlatform,
        .contentId = contentId,
        .title = title,
        .author = author,
        .sourceUrl = sourceUrl,
    };
}

// 一次完整的用户动作：粘贴链接 → 条目出现 → 下载 → 入库。
// 返回入库后的条目，失败返回 std::nullopt。
std::optional<MediaEntry> ingestThroughService(ApplicationService &service,
                                               FakeBackendAdapter &adapter,
                                               const MediaEntry &scripted,
                                               const TierSelection &tier = {})
{
    adapter.scriptResolution({scripted});
    if (!service.resolveUrl(scripted.sourceUrl))
        return std::nullopt;
    if (!service.download(service.resolvedEntries().first(), tier))
        return std::nullopt;
    // 库条目按最近入库在前，刚入库的那条在最前面。
    return service.library().entries().first();
}

// 条目的 sidecar 路径：与媒体文件同主名、扩展名换成 .json。
QString sidecarPathFor(const QString &libraryPath)
{
    const QFileInfo mediaFile(libraryPath);
    return mediaFile.dir().filePath(mediaFile.completeBaseName() + QStringLiteral(".json"));
}

// 入库条目的 sidecar。读不出来就是空对象。
QJsonObject readSidecar(const MediaEntry &ingested)
{
    QFile sidecarFile(sidecarPathFor(ingested.libraryPath));
    if (!sidecarFile.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(sidecarFile.readAll()).object();
}

// 主接缝夹具：临时库目录 + 临时临时区 + 假适配器已经接好。
class MainSeam
{
public:
    MainSeam()
        : library(libraryDir.path()),
          service(library),
          adapter(BackendId::YtDlp, kYouTubeHost, stagingDir.path())
    {
        service.addAdapter(&adapter);
    }

    std::optional<MediaEntry> ingest(const MediaEntry &scripted, const TierSelection &tier = {})
    {
        return ingestThroughService(service, adapter, scripted, tier);
    }

    QTemporaryDir libraryDir;
    QTemporaryDir stagingDir;
    MediaLibrary library;
    ApplicationService service;
    FakeBackendAdapter adapter;
};

// 条目入库时写全的元数据。重建要能把它一样一样读回来，缺一个就是 sidecar 白写了。
MediaEntry fullyReportedCandidate()
{
    MediaEntry scripted = candidate();
    scripted.durationSeconds = 213;
    scripted.sizeBytes = 243768398;
    scripted.resolutionHeight = 2160;
    scripted.uploadDate = QDate{2009, 10, 25};
    scripted.thumbnailUrl = QUrl{QStringLiteral("https://i.ytimg.com/vi/dQw4w9WgXcQ/maxres.jpg")};
    return scripted;
}

// 「不报错」要有断言才算数：装上消息处理器，重建期间一条 warning 都不许出现。
// 缺 sidecar 的文件是用户自己拷进来的正常情况，日志里冒出一条就是界面上那句「不做猜测」没说住。
class WarningCollector
{
public:
    WarningCollector()
    {
        s_sink = &m_messages;
        qInstallMessageHandler(&WarningCollector::collect);
    }
    ~WarningCollector()
    {
        qInstallMessageHandler(nullptr);
        s_sink = nullptr;
    }

    const QStringList &messages() const { return m_messages; }

private:
    static void collect(QtMsgType type, const QMessageLogContext &, const QString &message)
    {
        // 不用 type >= QtWarningMsg：QtInfoMsg 的枚举值排在 QtFatalMsg 之后，会被一起收进来。
        const bool isProblem =
            type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg;
        if (isProblem && s_sink)
            s_sink->append(message);
    }

    static inline QStringList *s_sink = nullptr;
    QStringList m_messages;
};

} // namespace

class TstApplicationService : public QObject
{
    Q_OBJECT

private slots:
    void resolvedEntryIsIngestedIntoLibraryWithProvenance();
    void urlNoAdapterAcceptsIsRejected();
    void ingestedFileFollowsUnifiedNamingTemplate();
    void missingAuthorOmitsTheWholeSegment();
    void charactersWindowsRejectsAreSanitized();
    void longFieldsAreTruncatedWithinTheBaseNameBudget();
    void secondVersionOfSameContentGetsItsOwnName();
    void sidecarSitsBesideMediaFileWithSameStem();
    void sidecarOmitsFieldsTheBackendDidNotReport();
    void resolvingStateSpansTheRequest();
    void downloadProgressReachesTheMainSeam();
    void tierSelectionIsHandedToTheAdapter();
    void staleResolutionDoesNotReplaceCurrentEntries();
    void libraryIsRebuiltFromTheDirectoryAlone();
    void mediaFileWithoutSidecarIsNotIndexed();
    void sidecarWhoseMediaFileIsGoneIsNotIndexed();
    void rebuiltEntriesComeMostRecentlyIngestedFirst();
    void removingAnEntryDeletesMediaFileAndSidecar();
    void removingOneVersionKeepsTheOther();
};

// 主接缝端到端：假适配器发出解析与完成事件后，媒体库状态与条目记录符合断言。
void TstApplicationService::resolvedEntryIsIngestedIntoLibraryWithProvenance()
{
    MainSeam seam;
    QVERIFY(seam.libraryDir.isValid());
    QVERIFY(seam.stagingDir.isValid());

    seam.adapter.scriptResolution({candidate()});
    QVERIFY(seam.service.resolveUrl(kYouTubeUrl));
    QCOMPARE(seam.service.resolvedEntries().size(), qsizetype{1});
    QVERIFY(seam.service.library().entries().isEmpty());

    const QSignalSpy libraryChanged{&seam.service, &ApplicationService::libraryChanged};
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first(), TierSelection{}));
    QCOMPARE(libraryChanged.size(), 1);

    QCOMPARE(seam.service.library().entries().size(), qsizetype{1});
    const MediaEntry ingested = seam.service.library().entries().first();
    QCOMPARE(ingested.platform, kPlatform);
    QCOMPARE(ingested.contentId, kContentId);
    QCOMPARE(ingested.title, kTitle);

    QVERIFY(ingested.provenance.has_value());
    QCOMPARE(ingested.provenance->backend, BackendId::YtDlp);
    QCOMPARE(ingested.provenance->watermarkFree, true);

    const QString stagedFilePath =
        QDir(seam.stagingDir.path()).absoluteFilePath(kContentId + QStringLiteral(".mp4"));
    QVERIFY(QFileInfo::exists(ingested.libraryPath));
    QCOMPARE(QFileInfo(ingested.libraryPath).absolutePath(),
             QDir(seam.libraryDir.path()).absolutePath());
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

void TstApplicationService::ingestedFileFollowsUnifiedNamingTemplate()
{
    MainSeam seam;
    const auto ingested = seam.ingest(candidate());
    QVERIFY(ingested.has_value());

    QCOMPARE(QFileInfo(ingested->libraryPath).fileName(),
             QStringLiteral("[youtube] Rick Astley - Never Gonna Give You Up [dQw4w9WgXcQ].mp4"));
}

// 缺字段整段省略：作者没有就连 " - " 一起不写，不留悬空分隔符。
void TstApplicationService::missingAuthorOmitsTheWholeSegment()
{
    MainSeam seam;
    const auto ingested = seam.ingest(candidate(kTitle, QString()));
    QVERIFY(ingested.has_value());

    QCOMPARE(QFileInfo(ingested->libraryPath).fileName(),
             QStringLiteral("[youtube] Never Gonna Give You Up [dQw4w9WgXcQ].mp4"));
}

void TstApplicationService::charactersWindowsRejectsAreSanitized()
{
    MainSeam seam;
    // 中文书名号在 NTFS 上合法，冒号不合法；一起测免得只覆盖了 ASCII。
    const auto ingested = seam.ingest(candidate(QStringLiteral("【4K】Give You Up: Official*Video?")));
    QVERIFY(ingested.has_value());

    QCOMPARE(QFileInfo(ingested->libraryPath).fileName(),
             QStringLiteral("[youtube] Rick Astley - 【4K】Give You Up Official Video [dQw4w9WgXcQ].mp4"));
    QVERIFY(QFileInfo::exists(ingested->libraryPath));
}

void TstApplicationService::longFieldsAreTruncatedWithinTheBaseNameBudget()
{
    MainSeam seam;
    // 内容 ID 取 40 字符：平台与内容 ID 是去重键的两半，不许截，
    // 于是主名总上限只能从标题上砍——这条就是砍的那一段。
    const QString longContentId(40, u'x');
    const MediaEntry scripted = candidate(QString(300, u'a'), QString(200, u'b'), longContentId);

    // expectedTail 分开传：撞名后缀接在内容 ID 之后，第二个版本的主名尾巴是 " (2)"。
    const auto withinBudget = [&](const std::optional<MediaEntry> &ingested,
                                  const QString &expectedTail) {
        QVERIFY(ingested.has_value());
        const QString baseName = QFileInfo(ingested->libraryPath).completeBaseName();
        // 具名 QByteArray 而不是就地 qPrintable：QVERIFY2 的消息指针不能指向临时量。
        const QByteArray why =
            QStringLiteral("%1 字符：%2").arg(baseName.size()).arg(baseName).toUtf8();
        QVERIFY2(baseName.size() <= 150, why.constData());
        QVERIFY(baseName.startsWith(QStringLiteral("[youtube] ")));
        QVERIFY2(baseName.endsWith(expectedTail), why.constData());
    };

    const QString idTail = QStringLiteral(" [%1]").arg(longContentId);
    const auto first = seam.ingest(scripted);
    withinBudget(first, idTail);

    // 撞名后缀是截断之后才接上去的，不预留位置就会把第二个版本顶出上限。
    const auto second = seam.ingest(scripted);
    withinBudget(second, idTail + QStringLiteral(" (2)"));

    QVERIFY(QFileInfo(first->libraryPath).completeBaseName()
            != QFileInfo(second->libraryPath).completeBaseName());
}

// 同一条内容的无水印与带水印版本共存为两条条目（spec 去重节），
// 所以撞名不是错误：第二条顺延，两条都要在库里能被找到。
void TstApplicationService::secondVersionOfSameContentGetsItsOwnName()
{
    MainSeam seam;
    const auto first = seam.ingest(candidate());
    QVERIFY(first.has_value());
    const auto second = seam.ingest(candidate());
    QVERIFY(second.has_value());

    QCOMPARE(QFileInfo(first->libraryPath).fileName(),
             QStringLiteral("[youtube] Rick Astley - Never Gonna Give You Up [dQw4w9WgXcQ].mp4"));
    QCOMPARE(QFileInfo(second->libraryPath).fileName(),
             QStringLiteral("[youtube] Rick Astley - Never Gonna Give You Up [dQw4w9WgXcQ] (2).mp4"));
    QCOMPARE(seam.service.library().entries().size(), qsizetype{2});
    QVERIFY(QFileInfo::exists(first->libraryPath));
    QVERIFY(QFileInfo::exists(second->libraryPath));

    // 两个版本各带自己的 sidecar，不然第二个会把第一个的元数据盖掉。
    QVERIFY(QFileInfo::exists(QDir(seam.libraryDir.path())
                                  .filePath(QStringLiteral("[youtube] Rick Astley - Never Gonna "
                                                           "Give You Up [dQw4w9WgXcQ].json"))));
    QVERIFY(QFileInfo::exists(QDir(seam.libraryDir.path())
                                  .filePath(QStringLiteral("[youtube] Rick Astley - Never Gonna "
                                                           "Give You Up [dQw4w9WgXcQ] (2).json"))));
}

void TstApplicationService::sidecarSitsBesideMediaFileWithSameStem()
{
    MainSeam seam;
    auto scripted = candidate();
    scripted.durationSeconds = 213;
    scripted.sizeBytes = 243768398;
    scripted.resolutionHeight = 2160;
    scripted.uploadDate = QDate{2009, 10, 25};
    scripted.thumbnailUrl = QUrl{QStringLiteral("https://i.ytimg.com/vi/dQw4w9WgXcQ/maxres.jpg")};

    const auto ingested = seam.ingest(scripted);
    QVERIFY(ingested.has_value());

    const QFileInfo mediaFile(ingested->libraryPath);
    const QString sidecarPath =
        mediaFile.dir().filePath(mediaFile.completeBaseName() + QStringLiteral(".json"));
    const QByteArray missingSidecar = sidecarPath.toUtf8();
    QVERIFY2(QFileInfo::exists(sidecarPath), missingSidecar.constData());

    const QJsonObject sidecar = readSidecar(*ingested);
    QVERIFY(!sidecar.isEmpty());
    QCOMPARE(sidecar.value(QStringLiteral("platform")).toString(), kPlatform);
    QCOMPARE(sidecar.value(QStringLiteral("contentId")).toString(), kContentId);
    QCOMPARE(sidecar.value(QStringLiteral("title")).toString(), kTitle);
    QCOMPARE(sidecar.value(QStringLiteral("author")).toString(), kAuthor);
    QCOMPARE(sidecar.value(QStringLiteral("sourceUrl")).toString(), kYouTubeUrl.toString());
    QCOMPARE(sidecar.value(QStringLiteral("mediaType")).toString(), QStringLiteral("video"));
    // sidecar 与媒体文件同主名但不同扩展名，光看 sidecar 自己推不出媒体文件叫什么。
    QCOMPARE(sidecar.value(QStringLiteral("fileName")).toString(), mediaFile.fileName());
    QCOMPARE(sidecar.value(QStringLiteral("durationSeconds")).toVariant().toLongLong(), qint64{213});
    QCOMPARE(sidecar.value(QStringLiteral("sizeBytes")).toVariant().toLongLong(),
             qint64{243768398});
    QCOMPARE(sidecar.value(QStringLiteral("resolutionHeight")).toInt(), 2160);
    QCOMPARE(sidecar.value(QStringLiteral("uploadDate")).toString(),
             QStringLiteral("2009-10-25"));
    // 缩略图地址也要存：票 03 只靠扫描库目录重建索引，不存就重建不出条目行的图。
    QCOMPARE(sidecar.value(QStringLiteral("thumbnailUrl")).toString(),
             scripted.thumbnailUrl.toString());

    const QJsonObject provenance = sidecar.value(QStringLiteral("provenance")).toObject();
    QCOMPARE(provenance.value(QStringLiteral("backend")).toString(), QStringLiteral("yt-dlp"));
    QCOMPARE(provenance.value(QStringLiteral("watermarkFree")).toBool(), true);

    // 库目录里只有媒体文件与它的 sidecar，没别的残留。
    QCOMPARE(QDir(seam.libraryDir.path()).entryList(QDir::Files).size(), 2);
}

// 缺的字段整段省略、不写 null：票 03 读回来时「没有这个键」就是「后端没报」，
// 写成 null 就成了「后端报了一个空值」，两件事在库目录里必须能分开。
void TstApplicationService::sidecarOmitsFieldsTheBackendDidNotReport()
{
    MainSeam seam;
    const auto ingested = seam.ingest(candidate(kTitle, QString()));
    QVERIFY(ingested.has_value());

    const QJsonObject sidecar = readSidecar(*ingested);
    QVERIFY(!sidecar.isEmpty());

    // 认得出这条内容、找得到媒体文件、说得清出处，这四样任何时候都在。
    QVERIFY(sidecar.contains(QStringLiteral("platform")));
    QVERIFY(sidecar.contains(QStringLiteral("contentId")));
    QVERIFY(sidecar.contains(QStringLiteral("fileName")));
    QVERIFY(sidecar.contains(QStringLiteral("provenance")));

    for (const char *key : {"author",
                            "durationSeconds",
                            "sizeBytes",
                            "resolutionHeight",
                            "uploadDate",
                            "thumbnailUrl"}) {
        QVERIFY2(!sidecar.contains(QLatin1StringView{key}), key);
    }
}

// 「有一次解析在飞」是服务层的状态，不是调用方按调用前后推断出来的：
// 真适配器异步、假适配器同步，推断在同步那条路上永远收不了尾（界面卡在骨架行）。
void TstApplicationService::resolvingStateSpansTheRequest()
{
    MainSeam seam;
    seam.adapter.holdResolution(true);

    const QSignalSpy resolving{&seam.service, &ApplicationService::resolvingChanged};
    const QSignalSpy entries{&seam.service, &ApplicationService::resolvedEntriesChanged};

    QCOMPARE(seam.service.isResolving(), false);
    QVERIFY(seam.service.resolveUrl(kYouTubeUrl));
    QCOMPARE(seam.service.isResolving(), true);
    // 新请求一开始，上一次的条目就先从列表里下去。
    QVERIFY(seam.service.resolvedEntries().isEmpty());
    QVERIFY(resolving.size() >= 1);
    QVERIFY(entries.size() >= 1);

    emit seam.adapter.resolved(kYouTubeUrl, {candidate()});

    QCOMPARE(seam.service.isResolving(), false);
    QCOMPARE(seam.service.resolvedEntries().size(), qsizetype{1});
    QCOMPARE(resolving.size(), 2);
}

void TstApplicationService::downloadProgressReachesTheMainSeam()
{
    MainSeam seam;
    seam.adapter.scriptResolution({candidate()});
    QVERIFY(seam.service.resolveUrl(kYouTubeUrl));

    const QSignalSpy progress{&seam.service, &ApplicationService::downloadProgressed};
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first(), TierSelection{}));
    QVERIFY(progress.size() >= 1);

    const DownloadProgress reported = progress.first().at(0).value<DownloadProgress>();
    QCOMPARE(reported.platform, kPlatform);
    QCOMPARE(reported.contentId, kContentId);
    QVERIFY(reported.totalBytes.has_value());
}

void TstApplicationService::tierSelectionIsHandedToTheAdapter()
{
    MainSeam seam;
    const TierSelection tier{MediaType::Audio, QualityTier::Resolution720};
    QVERIFY(seam.ingest(candidate(), tier).has_value());

    QVERIFY(seam.adapter.lastRequestedTier().has_value());
    QVERIFY(*seam.adapter.lastRequestedTier() == tier);
}

// 真实适配器的解析是异步子进程：前一次请求的结果姗姗来迟时，不能覆盖当前请求的条目列表。
void TstApplicationService::staleResolutionDoesNotReplaceCurrentEntries()
{
    MainSeam seam;
    seam.adapter.scriptResolution({candidate(kTitle, kAuthor, kContentId, kOtherYouTubeUrl)});
    QVERIFY(seam.service.resolveUrl(kOtherYouTubeUrl));

    emit seam.adapter.resolved(kYouTubeUrl, {candidate()});

    QCOMPARE(seam.service.resolvedEntries().size(), qsizetype{1});
    QCOMPARE(seam.service.resolvedEntries().first().sourceUrl, kOtherYouTubeUrl);
}

// 库目录是唯一物理事实来源：重启之后只靠扫描它，就要把库内容原样重建出来。
void TstApplicationService::libraryIsRebuiltFromTheDirectoryAlone()
{
    MainSeam seam;
    const MediaEntry scripted = fullyReportedCandidate();
    const auto ingested = seam.ingest(scripted);
    QVERIFY(ingested.has_value());

    // 第二个服务层建在同一个库目录上，不给适配器：它读得到的只有目录里的东西。
    const ApplicationService restarted{MediaLibrary{seam.libraryDir.path()}};

    QCOMPARE(restarted.library().entries().size(), qsizetype{1});
    const MediaEntry rebuilt = restarted.library().entries().first();

    QCOMPARE(rebuilt.platform, scripted.platform);
    QCOMPARE(rebuilt.contentId, scripted.contentId);
    QCOMPARE(rebuilt.title, scripted.title);
    QCOMPARE(rebuilt.author, scripted.author);
    QCOMPARE(rebuilt.sourceUrl, scripted.sourceUrl);
    QCOMPARE(rebuilt.thumbnailUrl, scripted.thumbnailUrl);
    // 比名字而不是比枚举：QCOMPARE 打不出枚举值，打得出名字。
    QCOMPARE(mediaTypeName(rebuilt.mediaType), mediaTypeName(scripted.mediaType));

    QVERIFY(rebuilt.durationSeconds.has_value());
    QCOMPARE(*rebuilt.durationSeconds, *scripted.durationSeconds);
    QVERIFY(rebuilt.sizeBytes.has_value());
    QCOMPARE(*rebuilt.sizeBytes, *scripted.sizeBytes);
    QVERIFY(rebuilt.resolutionHeight.has_value());
    QCOMPARE(*rebuilt.resolutionHeight, *scripted.resolutionHeight);
    QVERIFY(rebuilt.uploadDate.has_value());
    QCOMPARE(rebuilt.uploadDate->toString(Qt::ISODate),
             scripted.uploadDate->toString(Qt::ISODate));

    QVERIFY(rebuilt.provenance.has_value());
    QCOMPARE(backendName(rebuilt.provenance->backend),
             backendName(ingested->provenance->backend));
    QCOMPARE(rebuilt.provenance->watermarkFree, ingested->provenance->watermarkFree);

    // 库路径要指回原来那个文件，界面才打得开位置、删得掉。
    QCOMPARE(QFileInfo(rebuilt.libraryPath).fileName(),
             QFileInfo(ingested->libraryPath).fileName());
    QVERIFY(QFileInfo::exists(rebuilt.libraryPath));
}

// 用户自己往库目录里拷了个文件：没有 sidecar 就不进索引，不报错，也不动它。
void TstApplicationService::mediaFileWithoutSidecarIsNotIndexed()
{
    MainSeam seam;
    const auto ingested = seam.ingest(candidate());
    QVERIFY(ingested.has_value());

    const QString strayPath =
        QDir(seam.libraryDir.path()).filePath(QStringLiteral("自己拷进来的.mp4"));
    {
        QFile stray(strayPath);
        QVERIFY(stray.open(QIODevice::WriteOnly));
        stray.write("not a real video");
    }

    WarningCollector warnings;
    const ApplicationService restarted{MediaLibrary{seam.libraryDir.path()}};

    const QByteArray why = warnings.messages().join(QStringLiteral("; ")).toUtf8();
    QVERIFY2(warnings.messages().isEmpty(), why.constData());

    QCOMPARE(restarted.library().entries().size(), qsizetype{1});
    QCOMPARE(restarted.library().entries().first().contentId, kContentId);
    QVERIFY(QFileInfo::exists(strayPath));
}

// 反过来：sidecar 还在、媒体文件被用户在文件管理器里删了。索引里没有这一条，
// 而且重建只读不写——不替用户清理库目录。
void TstApplicationService::sidecarWhoseMediaFileIsGoneIsNotIndexed()
{
    MainSeam seam;
    const auto ingested = seam.ingest(candidate());
    QVERIFY(ingested.has_value());
    QVERIFY(QFile::remove(ingested->libraryPath));

    const ApplicationService restarted{MediaLibrary{seam.libraryDir.path()}};

    QVERIFY(restarted.library().entries().isEmpty());
    QVERIFY(QFileInfo::exists(sidecarPathFor(ingested->libraryPath)));
}

// 最近入库在前：排序依据是 sidecar 的修改时间（入库那一刻写下的文件）。
void TstApplicationService::rebuiltEntriesComeMostRecentlyIngestedFirst()
{
    MainSeam seam;
    const auto older = seam.ingest(candidate(kTitle, kAuthor, QStringLiteral("olderId")));
    QVERIFY(older.has_value());
    const auto newer = seam.ingest(candidate(kTitle, kAuthor, QStringLiteral("newerId")));
    QVERIFY(newer.has_value());

    // 顺序不靠两次写入隔了多少毫秒：把先入库那个 sidecar 的修改时间拨回昨天，
    // 这条断言就不受文件系统时间分辨率的影响。
    QFile olderSidecar(sidecarPathFor(older->libraryPath));
    QVERIFY(olderSidecar.open(QIODevice::ReadWrite));
    QVERIFY(olderSidecar.setFileTime(QDateTime::currentDateTime().addDays(-1),
                                     QFile::FileModificationTime));
    olderSidecar.close();

    const ApplicationService restarted{MediaLibrary{seam.libraryDir.path()}};

    QCOMPARE(restarted.library().entries().size(), qsizetype{2});
    QCOMPARE(restarted.library().entries().at(0).contentId, QStringLiteral("newerId"));
    QCOMPARE(restarted.library().entries().at(1).contentId, QStringLiteral("olderId"));
}

void TstApplicationService::removingAnEntryDeletesMediaFileAndSidecar()
{
    MainSeam seam;
    const auto ingested = seam.ingest(candidate());
    QVERIFY(ingested.has_value());
    const QString mediaPath = ingested->libraryPath;
    const QString sidecarPath = sidecarPathFor(mediaPath);
    QVERIFY(QFileInfo::exists(sidecarPath));

    // 不在索引里的条目删不动：界面递上来的可能是陈的路径，这时要说「没删成」而不是假装删了。
    QCOMPARE(seam.service.removeFromLibrary(QString()), false);
    QVERIFY(QFileInfo::exists(mediaPath));

    const QSignalSpy libraryChanged{&seam.service, &ApplicationService::libraryChanged};
    QVERIFY(seam.service.removeFromLibrary(ingested->libraryPath));
    QCOMPARE(libraryChanged.size(), 1);

    QVERIFY(seam.service.library().entries().isEmpty());
    QVERIFY(!QFileInfo::exists(mediaPath));
    QVERIFY(!QFileInfo::exists(sidecarPath));
    QCOMPARE(QDir(seam.libraryDir.path()).entryList(QDir::Files).size(), 0);

    // 删掉的东西不能被重建带回来。
    const ApplicationService restarted{MediaLibrary{seam.libraryDir.path()}};
    QVERIFY(restarted.library().entries().isEmpty());
}

// 同一条内容的两个版本共存为两条条目，删除只动被点的那一条。
void TstApplicationService::removingOneVersionKeepsTheOther()
{
    MainSeam seam;
    const auto first = seam.ingest(candidate());
    QVERIFY(first.has_value());
    const auto second = seam.ingest(candidate());
    QVERIFY(second.has_value());

    QVERIFY(seam.service.removeFromLibrary(first->libraryPath));

    QCOMPARE(seam.service.library().entries().size(), qsizetype{1});
    QCOMPARE(seam.service.library().entries().first().libraryPath, second->libraryPath);
    QVERIFY(!QFileInfo::exists(first->libraryPath));
    QVERIFY(!QFileInfo::exists(sidecarPathFor(first->libraryPath)));
    QVERIFY(QFileInfo::exists(second->libraryPath));
    QVERIFY(QFileInfo::exists(sidecarPathFor(second->libraryPath)));

    const ApplicationService restarted{MediaLibrary{seam.libraryDir.path()}};
    QCOMPARE(restarted.library().entries().size(), qsizetype{1});
    QCOMPARE(restarted.library().entries().first().libraryPath, second->libraryPath);
}

QTEST_GUILESS_MAIN(TstApplicationService)

#include "tst_applicationservice.moc"
