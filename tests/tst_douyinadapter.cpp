#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include <QtTest>

#include <core/backendid.h>
#include <core/douyinadapter.h>
#include <core/douyinoutput.h>
#include <core/platform.h>

using namespace octograb;

namespace {

const QString kDouyinPlatform = QStringLiteral("douyin");
const QString kDouyinContentId = QStringLiteral("7412345678901234567");
const QUrl kDouyinUrl{QStringLiteral("https://www.douyin.com/video/7412345678901234567")};

// 假上游目录：tests/fixtures/douyin-upstream 里那个 run.py 顶替 douyin-downloader。
// 它照真上游演两件事——单条失败时退出码仍是 0、产物落在配置 path 底下还套着层级。
QString fakeUpstreamDirectory()
{
    return QDir{QStringLiteral(OCTOGRAB_FIXTURE_DIR)}.filePath(QStringLiteral("douyin-upstream"));
}

MediaEntry douyinEntry(const QString &contentId = kDouyinContentId)
{
    return MediaEntry{
        .platform = kDouyinPlatform,
        .contentId = contentId,
        .title = QStringLiteral("抖音作品"),
        .author = QStringLiteral("抖音作者"),
        .sourceUrl = QUrl{QStringLiteral("https://www.douyin.com/video/%1").arg(contentId)},
    };
}

// 关心链接、路径与附件开关的那几条测试用的档位：一律按默认那一档递进去。
QString defaultQuality()
{
    return douyin::videoQualityFor(TierSelection{}.quality);
}

} // namespace

class TstDouyinAdapter : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void configCarriesTheLinkAndTheRunDirectory();
    void configSurvivesWindowsPaths();
    void configTurnsOffTheAttachmentsAndDoesNotInventACookie();
    void argumentsPointAtTheUpstreamRunPy();

    // 档位（票 06）：翻译与可用性都在适配器内部，纯函数那一半能不起进程就断言。
    void tiersTranslateToTheUpstreamQualityNames();
    void audioAndFourKAreUnsupportedWithAReason();
    void theRemainingTiersAreSupported();

    void loginExpiryPointsAtTheFix();
    void riskControlOffersTheGenericBackendAsTheWayOut();
    void outputWithoutAKnownAnchorGetsAGenericReason();

    void onlyDouyinLinksAreAccepted();
    void itCannotResolveButAlwaysEndsWithAFailureEvent();
    void itAlwaysReportsWatermarkFree();
    void missingDirectoryFailsWithoutStartingAProcess();

    // 下面三条真起进程，跑的是假上游。
    void productIsFoundRecursivelyAndIgnoredFilesAreNotTaken();
    void originalTierReachesTheUpstreamConfig();
    void blockedLinkFailsEvenThoughTheExitCodeIsZero();

private:
    QString m_python;
};

// 有两条测试要真起一个 Python 进程去跑假上游，所以机器上得有解释器。
// 找不到就在这里硬失败并说清为什么，不 skip：验不到的测试换绿比红更危险。
void TstDouyinAdapter::initTestCase()
{
    m_python = QStandardPaths::findExecutable(QStringLiteral("python"));
    QVERIFY2(!m_python.isEmpty(),
             "PATH 上没有 python：douyin 适配器那两条测试用假 run.py 顶替上游，需要解释器");
}

void TstDouyinAdapter::configCarriesTheLinkAndTheRunDirectory()
{
    const QString yaml = douyin::configYaml(kDouyinUrl.toString(),
                                           QStringLiteral("C:/temp/staging/douyin-741"),
                                           defaultQuality());

    // 链接进 link 列表、临时区进 path：上游的 -u 只是往 link 里追加，而配置文件不存在会直接退出，
    // 所以「只下一条」也得有一个配置文件。
    QVERIFY(yaml.contains(QStringLiteral("link:\n  - '%1'").arg(kDouyinUrl.toString())));
    QVERIFY(yaml.contains(QStringLiteral("path: 'C:/temp/staging/douyin-741'")));
}

// 反斜杠在 YAML 双引号标量里是转义符，会把 Windows 路径吃掉一半，所以配置里一律用单引号标量。
void TstDouyinAdapter::configSurvivesWindowsPaths()
{
    const QString yaml =
        douyin::configYaml(kDouyinUrl.toString(),
                           QStringLiteral("C:\\Users\\someone\\AppData\\Local\\Temp\\staging"),
                           defaultQuality());

    QVERIFY(yaml.contains(QStringLiteral("path: 'C:/Users/someone/AppData/Local/Temp/staging'")));
    QVERIFY(!yaml.contains(QLatin1Char('\\')));
}

void TstDouyinAdapter::configTurnsOffTheAttachmentsAndDoesNotInventACookie()
{
    const QString yaml =
        douyin::configYaml(kDouyinUrl.toString(), QStringLiteral("C:/staging"), defaultQuality());

    // 认产物靠「目录里出现了哪个视频」，上游多落一个 .json 就多一个认错人的机会。
    QVERIFY(yaml.contains(QStringLiteral("video: true")));
    for (const char *key : {"music", "cover", "avatar", "json"})
        QVERIFY2(yaml.contains(QStringLiteral("%1: false").arg(QLatin1StringView{key})), key);

    // cookie 一律不写：上游自己会去它目录下的 config/cookies.json 找，登录态是票 07 的事。
    // 这里替它编一个值等于把「没登录」这个真原因藏起来。
    QVERIFY(!yaml.contains(QStringLiteral("cookie")));
}

// 上游认 original / highest / lowest / 1440p…360p（2026-10-31 读上游 config.example.yml
// 与 core/downloader_base.py 的 _QUALITY_TARGET_WIDTH 核实）。认不出的值它按 highest 处理，
// 那是一次界面上看不见的降级——所以翻不出来的档在这边就标成不可用（下一条测试），不递过去。
void TstDouyinAdapter::tiersTranslateToTheUpstreamQualityNames()
{
    // 「原始」在上游是一个独立选项（探测上传原片，可能比最高转码档大数倍），
    // 与「最高可用」（只在转码档阶梯里挑）不是同一档。yt-dlp 那边两档同值，区别只在这里成立。
    QCOMPARE(douyin::videoQualityFor(QualityTier::Original), QStringLiteral("original"));
    QCOMPARE(douyin::videoQualityFor(QualityTier::BestAvailable), QStringLiteral("highest"));
    QCOMPARE(douyin::videoQualityFor(QualityTier::Resolution1080), QStringLiteral("1080p"));
    QCOMPARE(douyin::videoQualityFor(QualityTier::Resolution720), QStringLiteral("720p"));
}

// spec 的 Out of Scope：抖音后端的音频档不实现，UI 灰掉。4K 同理——上游的质量阶梯最高 1440p。
void TstDouyinAdapter::audioAndFourKAreUnsupportedWithAReason()
{
    const DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, QDir::tempPath()};

    const TierSupport audio = adapter.supportsMediaType(MediaType::Audio);
    QCOMPARE(audio.supported, false);
    // 原因是给界面直接显示的短语，所以它得说出「为什么没有」，不能只有一个空串。
    QVERIFY(!audio.reason.isEmpty());

    const TierSupport fourK = adapter.supportsQuality(QualityTier::Resolution2160);
    QCOMPARE(fourK.supported, false);
    // 说出上游真实的上限，用户才知道该退到哪一档。
    QVERIFY2(fourK.reason.contains(QStringLiteral("1440p")), fourK.reason.toUtf8().constData());

    // 适配器只是把纯函数的结论转出来：两边必须是同一个答案，否则界面灰掉的与真跑的不是同一件事。
    QCOMPARE(douyin::mediaTypeSupport(MediaType::Audio), audio);
    QCOMPARE(douyin::qualitySupport(QualityTier::Resolution2160), fourK);
}

void TstDouyinAdapter::theRemainingTiersAreSupported()
{
    const DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, QDir::tempPath()};

    QCOMPARE(adapter.supportsMediaType(MediaType::Video).supported, true);
    for (const QualityTier quality : {QualityTier::Original,
                                      QualityTier::BestAvailable,
                                      QualityTier::Resolution1080,
                                      QualityTier::Resolution720})
        QCOMPARE(adapter.supportsQuality(quality).supported, true);
}

void TstDouyinAdapter::argumentsPointAtTheUpstreamRunPy()
{
    const QStringList arguments =
        douyin::downloadArguments(QStringLiteral("D:/tools/douyin-downloader"),
                                  QStringLiteral("C:/staging/config.yml"));

    // 具名变量而不是就地 QStringList{...}：QCOMPARE 是宏，初始化列表里的逗号会被当成宏分隔符。
    const QStringList expected{QStringLiteral("D:/tools/douyin-downloader/run.py"),
                               QStringLiteral("-c"),
                               QStringLiteral("C:/staging/config.yml")};
    QCOMPARE(arguments, expected);
}

// 这三条失败原因的输入是按上游源码里的特征串拼的（core/item_reasons.py 的
// FAIL_DETAIL_UNAVAILABLE、api_client.py 的 ArgusSecurityPlugin 与 LoginRequiredError），
// 不是录制的真实输出：本机没装上游。装好之后要按它实际打印的文字校准 douyinoutput.cpp 那张表。
void TstDouyinAdapter::loginExpiryPointsAtTheFix()
{
    const QString reason =
        douyin::failureReason(QStringLiteral("ERROR: LoginRequiredError: status_code=2483"));

    // 登录态过期要指向修复入口（spec 故事 32），所以原因里得有「重新登录」这个动作。
    QVERIFY(reason.contains(QStringLiteral("登录")));
    QVERIFY(reason.contains(QStringLiteral("cookie")));
}

void TstDouyinAdapter::riskControlOffersTheGenericBackendAsTheWayOut()
{
    for (const QString &output : {QStringLiteral("抖音未返回作品详情（可能触发了风控验证）"),
                                  QStringLiteral("blocked by ArgusSecurityPlugin")}) {
        const QString reason = douyin::failureReason(output);
        const QByteArray why = reason.toUtf8();
        // 风控这条路刷 cookie 与重试都无效（上游 README 自述），所以出路只能是换通用后端。
        QVERIFY2(reason.contains(QStringLiteral("风控")), why.constData());
        QVERIFY2(reason.contains(QStringLiteral("yt-dlp")), why.constData());
    }
}

void TstDouyinAdapter::outputWithoutAKnownAnchorGetsAGenericReason()
{
    const QString reason =
        douyin::failureReason(QStringLiteral("Traceback: KeyError: 'aweme_id'"));

    QVERIFY(reason.contains(QStringLiteral("douyin-downloader")));
    // ui.md 文案格式：两句封顶，不贴后端原文。
    QVERIFY(!reason.contains(QStringLiteral("Traceback")));
    QCOMPARE(reason.count(u'。'), qsizetype{2});
}

void TstDouyinAdapter::onlyDouyinLinksAreAccepted()
{
    const DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, QDir::tempPath()};

    QCOMPARE(backendName(adapter.id()), QStringLiteral("douyin-downloader"));
    QCOMPARE(adapter.accepts(kDouyinUrl), true);
    // 分享链接与短链是另外的域名，指向同一批内容。
    QCOMPARE(adapter.accepts(QUrl{QStringLiteral("https://www.iesdouyin.com/share/video/741")}),
             true);
    QCOMPARE(adapter.accepts(QUrl{QStringLiteral("https://v.douyin.com/abcd/")}), true);
    QCOMPARE(adapter.accepts(QUrl{QStringLiteral("https://www.youtube.com/watch?v=x")}), false);
    // 认后缀而不是包含：notdouyin.com 不该被认进来。
    QCOMPARE(adapter.accepts(QUrl{QStringLiteral("https://notdouyin.com/video/1")}), false);
}

// canResolve() 答 false：上游 CLI 一跑就是下载，让它解析等于偷偷替用户下了一次。
// 但真被调用了也必须收尾——什么都不发的话界面会永远停在「正在解析…」。
void TstDouyinAdapter::itCannotResolveButAlwaysEndsWithAFailureEvent()
{
    DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, QDir::tempPath()};
    QCOMPARE(adapter.canResolve(), false);

    const QSignalSpy resolved{&adapter, &BackendAdapter::resolved};
    const QSignalSpy failed{&adapter, &BackendAdapter::resolveFailed};
    adapter.resolve(kDouyinUrl);

    QCOMPARE(resolved.size(), 0);
    QCOMPARE(failed.size(), 1);
    QCOMPARE(failed.first().at(0).value<ResolveFailure>().requestUrl, kDouyinUrl);
}

void TstDouyinAdapter::itAlwaysReportsWatermarkFree()
{
    const DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, QDir::tempPath()};

    const Provenance provenance = adapter.provenanceFor(kDouyinPlatform);
    QCOMPARE(backendName(provenance.backend), QStringLiteral("douyin-downloader"));
    QCOMPARE(provenance.watermarkFree, true);
}

// 目录还没配是合法状态（用户没自备上游）。这时不许去起一个注定失败的进程，
// 而要给一句能照着做的原因——服务层拿到它就接着回退到通用后端。
void TstDouyinAdapter::missingDirectoryFailsWithoutStartingAProcess()
{
    QTemporaryDir staging;
    QVERIFY(staging.isValid());
    DouyinAdapter adapter{QString(), m_python, staging.path()};

    const QSignalSpy failed{&adapter, &BackendAdapter::downloadFailed};
    adapter.download(douyinEntry(), TierSelection{});

    QCOMPARE(failed.size(), 1);
    const DownloadFailure reported = failed.first().at(0).value<DownloadFailure>();
    QCOMPARE(reported.platform, kDouyinPlatform);
    QCOMPARE(reported.contentId, kDouyinContentId);
    // 原因是「怎么办」而不是「哪出错了」：得指出那个能改的地方，用户才改得动。
    // 票 07 之后那是设置页，不再是环境变量名——环境变量还在，但它是覆盖用的。
    QVERIFY(reported.reason.contains(QStringLiteral("设置页")));
    // 临时区里连一个子目录都不该建出来。
    QCOMPARE(QDir(staging.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 0);
}

void TstDouyinAdapter::productIsFoundRecursivelyAndIgnoredFilesAreNotTaken()
{
    QTemporaryDir staging;
    QVERIFY(staging.isValid());
    DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, staging.path()};

    const QSignalSpy completed{&adapter, &BackendAdapter::downloadCompleted};
    const QSignalSpy failed{&adapter, &BackendAdapter::downloadFailed};
    adapter.download(douyinEntry(), TierSelection{});

    QTRY_COMPARE_WITH_TIMEOUT(completed.size(), 1, 30000);
    QCOMPARE(failed.size(), 0);

    const DownloadOutcome outcome = completed.first().at(0).value<DownloadOutcome>();
    QCOMPARE(outcome.platform, kDouyinPlatform);
    QCOMPARE(outcome.contentId, kDouyinContentId);
    QCOMPARE(backendName(outcome.provenance.backend), QStringLiteral("douyin-downloader"));
    QCOMPARE(outcome.provenance.watermarkFree, true);

    // 假上游把产物落在 path/作者/video/ 底下，旁边还有一个同主名的 .jpg：
    // 认出这个 .mp4 说明扫描是递归的，也说明附件没被当成产物。
    const QFileInfo product(outcome.stagedFilePath);
    QVERIFY(product.exists());
    QCOMPARE(product.suffix(), QStringLiteral("mp4"));
    QCOMPARE(product.dir().dirName(), QStringLiteral("video"));
}

// 票 06 的验收项「douyin 的『原始』档翻译为其 original 语义」，走完整条链断言：
// 用户选的档位 → 适配器翻译 → 上游真读到的那份配置文件。翻译只发生在适配器内部，
// 所以能在界面上看得见的证据就是这一份配置。
void TstDouyinAdapter::originalTierReachesTheUpstreamConfig()
{
    QTemporaryDir staging;
    QVERIFY(staging.isValid());
    DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, staging.path()};

    const QSignalSpy completed{&adapter, &BackendAdapter::downloadCompleted};
    adapter.download(douyinEntry(), TierSelection{MediaType::Video, QualityTier::Original});
    QTRY_COMPARE_WITH_TIMEOUT(completed.size(), 1, 30000);

    QFile config(QDir(staging.path()).filePath(QStringLiteral("douyin-%1/config.yml")
                                                   .arg(kDouyinContentId)));
    QVERIFY(config.open(QIODevice::ReadOnly));
    const QString yaml = QString::fromUtf8(config.readAll());
    QVERIFY2(yaml.contains(QStringLiteral("video_quality: 'original'")), yaml.toUtf8().constData());
}

// 上游单条失败时进程仍然以 0 退出，所以「退出码是 0」不等于「下到了」。
// 认成败的唯一依据是临时区里有没有出现产物。
void TstDouyinAdapter::blockedLinkFailsEvenThoughTheExitCodeIsZero()
{
    QTemporaryDir staging;
    QVERIFY(staging.isValid());
    DouyinAdapter adapter{fakeUpstreamDirectory(), m_python, staging.path()};

    // 假上游看到链接里有 "blocked" 就演风控命中：打印原因、不写产物、退出 0。
    const MediaEntry blocked = douyinEntry(QStringLiteral("blocked741"));

    const QSignalSpy completed{&adapter, &BackendAdapter::downloadCompleted};
    const QSignalSpy failed{&adapter, &BackendAdapter::downloadFailed};
    adapter.download(blocked, TierSelection{});

    QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 30000);
    QCOMPARE(completed.size(), 0);

    const DownloadFailure reported = failed.first().at(0).value<DownloadFailure>();
    QCOMPARE(reported.contentId, QStringLiteral("blocked741"));
    // 走的是风控那一条翻译，不是兜底的那一句。上游打的是中文，所以这一条也顺带盯住了
    // 「按 UTF-8 读它的 stdout」这件事——编码错了特征串就匹配不上，会掉进兜底话里。
    const QByteArray why = reported.reason.toUtf8();
    QVERIFY2(reported.reason.contains(QStringLiteral("风控")), why.constData());
}

QTEST_GUILESS_MAIN(TstDouyinAdapter)

#include "tst_douyinadapter.moc"
