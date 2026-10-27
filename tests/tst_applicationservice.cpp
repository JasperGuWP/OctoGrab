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

const QUrl kDouyinUrl{QStringLiteral("https://www.douyin.com/video/7412345678901234567")};
const QString kDouyinHost = QStringLiteral("www.douyin.com");
const QString kDouyinPlatform = QStringLiteral("douyin");
const QString kDouyinContentId = QStringLiteral("7412345678901234567");
const QString kDouyinTitle = QStringLiteral("抖音作品");

const QString kDouyinBackendName = QStringLiteral("douyin-downloader");
const QString kGenericBackendName = QStringLiteral("yt-dlp");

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

MediaEntry douyinCandidate(const QString &title = kDouyinTitle)
{
    return MediaEntry{
        .platform = kDouyinPlatform,
        .contentId = kDouyinContentId,
        .title = title,
        .author = QStringLiteral("抖音作者"),
        .sourceUrl = kDouyinUrl,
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
    if (!service.download(service.resolvedEntries().first().entry, tier))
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

// 抖音那一纵切的夹具：专用与通用两个适配器都接抖音 host，谁上由路由表决定。
// 真程序里的通用后端接任何 http/https 链接，所以它也接抖音链接——让假适配器接同一个 host，
// 断言的就是路由而不是 accepts。
class DouyinSeam
{
public:
    DouyinSeam()
        : library(libraryDir.path()),
          service(library),
          specialized(BackendId::DouyinDownloader, kDouyinHost, specializedStaging.path()),
          generic(BackendId::YtDlp, kDouyinHost, genericStaging.path())
    {
        service.addAdapter(&specialized);
        service.addAdapter(&generic);
        // 通用后端在抖音上带水印、专用后端无水印：出处那一格的两种答案都从这里来。
        generic.scriptProvenance(Provenance{BackendId::YtDlp, false});
    }

    QTemporaryDir libraryDir;
    QTemporaryDir specializedStaging;
    QTemporaryDir genericStaging;
    MediaLibrary library;
    ApplicationService service;
    FakeBackendAdapter specialized;
    FakeBackendAdapter generic;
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

    // 票 04：路由、抖音默认、回退与出处。
    void douyinLinkIsRoutedToTheSpecializedBackendByDefault();
    void platformNotInTheRouteTableGoesToTheGenericBackend();
    void downloadFailureOnSpecializedBackendFallsBackToGeneric();
    void resolveFailureFallsBackWithoutChangingTheDownloadRoute();
    void failureAfterFallbackIsReportedWithTheLastReason();
    void routeDefaultChangeAppliesToTheNextPaste();
    void routeDefaultForAnUnknownPlatformIsRejected();
    void perEntryBackendOverrideIsUsed();
    void overrideCanPickTheSpecializedBackendBack();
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
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry, TierSelection{}));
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
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry, TierSelection{}));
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
    QCOMPARE(seam.service.resolvedEntries().first().entry.sourceUrl, kOtherYouTubeUrl);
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

// 验收项 1：粘贴抖音链接默认由 douyin 适配器处理。
// 两个适配器脚本不同标题的条目，谁的条目出现就是谁处理的——断言的是可观察结果，
// 不是「服务层调了哪个适配器」。
void TstApplicationService::douyinLinkIsRoutedToTheSpecializedBackendByDefault()
{
    DouyinSeam seam;
    QVERIFY(seam.libraryDir.isValid());
    QVERIFY(seam.specializedStaging.isValid());
    QVERIFY(seam.genericStaging.isValid());

    seam.specialized.scriptResolution({douyinCandidate()});
    seam.generic.scriptResolution({douyinCandidate(QStringLiteral("通用后端解析的版本"))});

    QVERIFY(seam.service.resolveUrl(kDouyinUrl));
    QCOMPARE(seam.service.resolvedEntries().size(), qsizetype{1});
    const RoutedEntry routed = seam.service.resolvedEntries().first();
    QCOMPARE(routed.entry.title, kDouyinTitle);

    // 出处那一格在还没下载时就能报：第一个是路由表选定的默认，后面是能覆盖成的其余后端。
    // 界面上那个下拉就是照这一列画的，所以顺序与水印标记一起断言。
    QCOMPARE(routed.routes.size(), qsizetype{2});
    QCOMPARE(backendName(routed.routes.at(0).backend), kDouyinBackendName);
    QCOMPARE(routed.routes.at(0).watermarkFree, true);
    QCOMPARE(backendName(routed.routes.at(1).backend), kGenericBackendName);
    QCOMPARE(routed.routes.at(1).watermarkFree, false);

    // 验收项 3 的「未回退」一半：下载由专用后端完成，出处就是它，且无水印。
    QVERIFY(seam.service.download(routed.entry, TierSelection{}));
    QCOMPARE(seam.service.library().entries().size(), qsizetype{1});

    const MediaEntry ingested = seam.service.library().entries().first();
    QVERIFY(ingested.provenance.has_value());
    QCOMPARE(backendName(ingested.provenance->backend), kDouyinBackendName);
    QCOMPARE(ingested.provenance->watermarkFree, true);
    QVERIFY(QFileInfo::exists(ingested.libraryPath));
}

// 路由表里没有的平台走通用后端：yt-dlp 覆盖上千个站点，表里只放需要表态的那几个。
void TstApplicationService::platformNotInTheRouteTableGoesToTheGenericBackend()
{
    QTemporaryDir libraryDir;
    QTemporaryDir stagingDir;
    QVERIFY(libraryDir.isValid());
    QVERIFY(stagingDir.isValid());

    ApplicationService service{MediaLibrary{libraryDir.path()}};
    FakeBackendAdapter specialized{BackendId::DouyinDownloader, kDouyinHost, stagingDir.path()};
    FakeBackendAdapter generic{BackendId::YtDlp, QStringLiteral("vimeo.com"), stagingDir.path()};
    service.addAdapter(&specialized);
    service.addAdapter(&generic);

    const QUrl vimeoUrl{QStringLiteral("https://vimeo.com/148751763")};
    const MediaEntry vimeoCandidate = MediaEntry{
        .platform = QStringLiteral("vimeo"),
        .contentId = QStringLiteral("148751763"),
        .title = QStringLiteral("Some Vimeo Video"),
        .sourceUrl = vimeoUrl,
    };
    generic.scriptResolution({vimeoCandidate});

    QVERIFY(service.resolveUrl(vimeoUrl));
    const RoutedEntry routed = service.resolvedEntries().first();
    // 专用后端不接这个链接，所以候选里只有通用后端一个：界面上不出下拉。
    QCOMPARE(routed.routes.size(), qsizetype{1});
    QCOMPARE(backendName(routed.routes.first().backend), kGenericBackendName);

    QVERIFY(service.download(routed.entry, TierSelection{}));
    QCOMPARE(backendName(service.library().entries().first().provenance->backend),
             kGenericBackendName);
}

// 验收项 2 与 3 的「回退」一半：专用后端下载失败时自动改用通用后端，条目照常入库，
// 出处如实改成 yt-dlp 且标注带水印。
void TstApplicationService::downloadFailureOnSpecializedBackendFallsBackToGeneric()
{
    DouyinSeam seam;
    seam.specialized.scriptResolution({douyinCandidate()});
    seam.specialized.scriptDownloadFailure(
        QStringLiteral("抖音的风控挡住了这次下载。稍后再试，或改用 yt-dlp（产物会带水印）。"));

    QVERIFY(seam.service.resolveUrl(kDouyinUrl));

    const QSignalSpy failed{&seam.service, &ApplicationService::downloadFailed};
    const QSignalSpy libraryChanged{&seam.service, &ApplicationService::libraryChanged};
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry, TierSelection{}));

    // 回退是既成事实而不是待办：用户不需要做任何事，界面上也不单独标（ui.md 状态与反馈 1），
    // 所以这里不该有失败事件，只该有一条入库了的条目。
    QCOMPARE(failed.size(), 0);
    QCOMPARE(libraryChanged.size(), 1);
    QCOMPARE(seam.service.library().entries().size(), qsizetype{1});

    const MediaEntry ingested = seam.service.library().entries().first();
    QCOMPARE(ingested.title, kDouyinTitle);
    QVERIFY(ingested.provenance.has_value());
    QCOMPARE(backendName(ingested.provenance->backend), kGenericBackendName);
    QCOMPARE(ingested.provenance->watermarkFree, false);
    QVERIFY(QFileInfo::exists(ingested.libraryPath));

    // 产物是从通用后端的临时区移进来的，专用后端那边一个文件都没落。
    QCOMPARE(QDir(seam.genericStaging.path()).entryList(QDir::Files).size(), 0);
}

// 真实的 douyin-downloader 就是这种适配器：CLI 一跑就是下载，没有「只取元数据」那一步，
// 所以解析让给通用后端。但下载的路由不受解析回退的影响——专用后端仍然是首选。
void TstApplicationService::resolveFailureFallsBackWithoutChangingTheDownloadRoute()
{
    DouyinSeam seam;
    seam.specialized.scriptResolveFailure(
        QStringLiteral("douyin-downloader 只能下载、不能只解析。改用通用后端解析这条链接。"));
    seam.specialized.scriptResolution({douyinCandidate()});
    seam.generic.scriptResolution({douyinCandidate()});

    QVERIFY(seam.service.resolveUrl(kDouyinUrl));
    QCOMPARE(seam.service.resolvedEntries().size(), qsizetype{1});
    QCOMPARE(seam.service.resolvedEntries().first().entry.title, kDouyinTitle);
    // 解析回退成功了就不算失败：失败原因是空的，界面不会拿它去显示什么。
    QVERIFY(seam.service.resolveFailureReason().isEmpty());
    QCOMPARE(seam.service.isResolving(), false);

    // 路由表说的仍然是专用后端，所以这一条由它下载完成，出处也是它。
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry, TierSelection{}));
    QCOMPARE(backendName(seam.service.library().entries().first().provenance->backend),
             kDouyinBackendName);
}

// 两个后端都没完成时才把失败报上来。报的是最后一次的原因：那一次才是「文件为什么没到手」
// 的直接答案。条目留在解析结果里，界面上那一行才有地方显示原因。
void TstApplicationService::failureAfterFallbackIsReportedWithTheLastReason()
{
    DouyinSeam seam;
    seam.specialized.scriptResolution({douyinCandidate()});
    seam.specialized.scriptDownloadFailure(QStringLiteral("抖音的风控挡住了这次下载。"));
    seam.generic.scriptDownloadFailure(QStringLiteral("yt-dlp 没能下完这条内容。"));

    QVERIFY(seam.service.resolveUrl(kDouyinUrl));

    const QSignalSpy failed{&seam.service, &ApplicationService::downloadFailed};
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry, TierSelection{}));

    QCOMPARE(failed.size(), 1);
    const DownloadFailure reported = failed.first().at(0).value<DownloadFailure>();
    QCOMPARE(reported.platform, kDouyinPlatform);
    QCOMPARE(reported.contentId, kDouyinContentId);
    QCOMPARE(reported.reason, QStringLiteral("yt-dlp 没能下完这条内容。"));

    QVERIFY(seam.service.library().entries().isEmpty());
    QCOMPARE(seam.service.resolvedEntries().size(), qsizetype{1});
}

// 验收项 4：改了路由默认表，之后新粘贴的按新默认执行；已经解析出来的那一屏也跟着改，
// 否则出处那一格会继续显示一个已经不作数的默认后端。
void TstApplicationService::routeDefaultChangeAppliesToTheNextPaste()
{
    DouyinSeam seam;
    seam.specialized.scriptResolution({douyinCandidate()});
    seam.generic.scriptResolution({douyinCandidate(QStringLiteral("通用后端解析的版本"))});

    QVERIFY(seam.service.resolveUrl(kDouyinUrl));
    QCOMPARE(backendName(seam.service.resolvedEntries().first().routes.first().backend),
             kDouyinBackendName);

    const QSignalSpy entriesChanged{&seam.service, &ApplicationService::resolvedEntriesChanged};
    QVERIFY(seam.service.setRouteDefault(kDouyinPlatform, BackendId::YtDlp));
    QCOMPARE(entriesChanged.size(), 1);
    QCOMPARE(backendName(seam.service.resolvedEntries().first().routes.first().backend),
             kGenericBackendName);

    // 新粘贴按新默认执行：解析与下载都落到通用后端上。
    QVERIFY(seam.service.resolveUrl(kDouyinUrl));
    QCOMPARE(seam.service.resolvedEntries().first().entry.title,
             QStringLiteral("通用后端解析的版本"));

    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry, TierSelection{}));
    const MediaEntry ingested = seam.service.library().entries().first();
    QCOMPARE(backendName(ingested.provenance->backend), kGenericBackendName);
    QCOMPARE(ingested.provenance->watermarkFree, false);
}

// 表只接受认得出名字的平台：凭空造一个键，设置页上就会多出一行永远查不到的假平台。
void TstApplicationService::routeDefaultForAnUnknownPlatformIsRejected()
{
    DouyinSeam seam;
    QCOMPARE(seam.service.setRouteDefault(QStringLiteral("不存在的平台"), BackendId::YtDlp), false);

    // 表没被动过：抖音的默认仍然是专用后端。
    seam.specialized.scriptResolution({douyinCandidate()});
    QVERIFY(seam.service.resolveUrl(kDouyinUrl));
    QCOMPARE(backendName(seam.service.resolvedEntries().first().routes.first().backend),
             kDouyinBackendName);
}

// 验收项 5：单条链接的覆盖生效。路由默认是专用后端，用户点名要通用后端。
void TstApplicationService::perEntryBackendOverrideIsUsed()
{
    DouyinSeam seam;
    seam.specialized.scriptResolution({douyinCandidate()});
    QVERIFY(seam.service.resolveUrl(kDouyinUrl));

    const QSignalSpy failed{&seam.service, &ApplicationService::downloadFailed};
    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry,
                                  TierSelection{},
                                  BackendId::YtDlp));
    QCOMPARE(failed.size(), 0);

    const MediaEntry ingested = seam.service.library().entries().first();
    QCOMPARE(backendName(ingested.provenance->backend), kGenericBackendName);
    QCOMPARE(ingested.provenance->watermarkFree, false);
}

// 反方向：表被改成了通用后端，用户仍然可以点名要专用后端拿无水印的那一版。
void TstApplicationService::overrideCanPickTheSpecializedBackendBack()
{
    DouyinSeam seam;
    QVERIFY(seam.service.setRouteDefault(kDouyinPlatform, BackendId::YtDlp));
    seam.generic.scriptResolution({douyinCandidate()});
    QVERIFY(seam.service.resolveUrl(kDouyinUrl));

    // 覆盖的下拉里两个后端都在，默认选中的是路由表给的那个。
    const QList<Provenance> routes = seam.service.resolvedEntries().first().routes;
    QCOMPARE(routes.size(), qsizetype{2});
    QCOMPARE(backendName(routes.at(0).backend), kGenericBackendName);
    QCOMPARE(backendName(routes.at(1).backend), kDouyinBackendName);

    QVERIFY(seam.service.download(seam.service.resolvedEntries().first().entry,
                                  TierSelection{},
                                  BackendId::DouyinDownloader));

    const MediaEntry ingested = seam.service.library().entries().first();
    QCOMPARE(backendName(ingested.provenance->backend), kDouyinBackendName);
    QCOMPARE(ingested.provenance->watermarkFree, true);
}

QTEST_GUILESS_MAIN(TstApplicationService)

#include "tst_applicationservice.moc"
