#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <QtTest>

#include <core/tier.h>
#include <core/wechatoutput.h>

using namespace octograb;

namespace {

const QString kRuntime = QStringLiteral("C:/Users/someone/AppData/Local/OctoGrab/wechat");
const QString kStaging = QStringLiteral("C:/Users/someone/AppData/Local/Temp/octograb-staging/wechat");

QByteArray readFixture(const QString &name)
{
    QFile file(QDir{QStringLiteral(OCTOGRAB_FIXTURE_DIR)}.filePath(QStringLiteral("wechat/") + name));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

// 写一个文件到临时区，返回它的绝对路径。
QString writeStagedFile(const QString &directory, const QString &fileName, const QByteArray &payload)
{
    const QString path = QDir(directory).filePath(fileName);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    file.write(payload);
    file.close();
    return path;
}

} // namespace

class TstWeChatOutput : public QObject
{
    Q_OBJECT

private slots:
    void configPointsTheProductsAtOurStagingDirectory();
    void configSurvivesWindowsPaths();
    void configKeepsTheProxyOutOfTheElevationPath();
    void configTurnsOffTheAttachments();
    void argumentsCarryTheConfigFile();

    void stagedFileNameCarriesAuthorDateAndTitle();
    void titleKeepsItsOwnSeparators();
    void missingFieldsAreOmittedNotInvented();
    void unparsableNameFallsBackToTheFileNameItself();
    void truncatedNameStillYieldsTheLeadingFields();

    void intermediateFilesAreNotProducts();
    void audioProductsAreAudio();

    void dedupeKeyFollowsTheContentNotTheName();
    void dedupeKeyIsMissingWhenTheFileIsNotReadable();

    void statusResponseSaysWhetherTheProxyIsUp();
    void garbageStatusResponseMeansNotUpYet();
    void certificateStatusCarriesThePem();
    void untrustedCertificateIsNotReportedAsTrusted();

    void portConflictGetsItsOwnSentence();
    void unknownStartupFailureGetsAGenericReason();
    void translatedReasonsStayShortAndDoNotQuoteTheBackend();
};

void TstWeChatOutput::configPointsTheProductsAtOurStagingDirectory()
{
    const QString yaml = wechat::configYaml(kRuntime, kStaging);

    // 产物落进我们的临时区，不落进用户的「下载」文件夹（上游的默认值）。
    QVERIFY2(yaml.contains(QStringLiteral("dir: '%1'").arg(kStaging)), qPrintable(yaml));
    // 模板是我们的接口：作者与发布日期只能靠文件名带出来（产物没有 URL 与内容 ID）。
    QVERIFY(yaml.contains(QStringLiteral("{{created_at}}~{{author}}~{{title}}")));
    // 运行时目录（上游的 data.db）与临时区分开：临时区是被监视的，db 落进去就会被当产物看。
    QVERIFY(yaml.contains(QStringLiteral("workdir: '%1'").arg(kRuntime)));
    QVERIFY(yaml.contains(QStringLiteral("filepath: '%1/data.db'").arg(kRuntime)));
}

// 反斜杠在 YAML 双引号标量里是转义符，会把 Windows 路径吃掉一半，所以一律用单引号标量
// 与正斜杠（与 douyin::configYaml 同一个做法）。
void TstWeChatOutput::configSurvivesWindowsPaths()
{
    const QString yaml = wechat::configYaml(QStringLiteral("C:\\Users\\someone\\OctoGrab\\wechat"),
                                           QStringLiteral("C:\\Temp\\octograb-staging\\wechat"));

    QVERIFY(yaml.contains(QStringLiteral("dir: 'C:/Temp/octograb-staging/wechat'")));
    QVERIFY(yaml.contains(QStringLiteral("workdir: 'C:/Users/someone/OctoGrab/wechat'")));
    QVERIFY(!yaml.contains(QLatin1Char('\\')));
}

// 这三个键决定了上游会不会背着我们提权、会不会在证书还没装好时就把整机流量导进代理。
void TstWeChatOutput::configKeepsTheProxyOutOfTheElevationPath()
{
    const QString yaml = wechat::configYaml(kRuntime, kStaging);

    QVERIFY(yaml.contains(QStringLiteral("skipInstallRootCert: true")));
    // 代理要起（注入靠它），但系统代理由我们在证书确认受信之后自己打开。
    QVERIFY(yaml.contains(QStringLiteral("enabled: true")));
    QVERIFY(yaml.contains(QStringLiteral("system: false")));
    // tun 为真会让上游走另一条提权路径，显式写死而不是靠默认值。
    QVERIFY(yaml.contains(QStringLiteral("tun: false")));
}

// 封面与图集会作为独立资源落进同一个目录：不关掉，临时区里就会多出 .jpg，
// 而认产物靠扩展名，多一类文件就多一种认错的机会。
// frontend 保持上游默认的 false：true 是"走网页前端下载"那种模式，会让 download.dir 失效，
// 与注入按钮那条路无关，但写死比靠默认值少一个上游改默认就跑偏的机会。
void TstWeChatOutput::configTurnsOffTheAttachments()
{
    const QString yaml = wechat::configYaml(kRuntime, kStaging);

    QVERIFY(yaml.contains(QStringLiteral("cover: false")));
    QVERIFY(yaml.contains(QStringLiteral("frontend: false")));
}

void TstWeChatOutput::argumentsCarryTheConfigFile()
{
    const QStringList arguments = wechat::startArguments(QStringLiteral("C:/somewhere/config.yaml"));

    QCOMPARE(arguments,
             (QStringList{QStringLiteral("-c"), QStringLiteral("C:/somewhere/config.yaml")}));
}

void TstWeChatOutput::stagedFileNameCarriesAuthorDateAndTitle()
{
    // 1761724800 = 2025-10-29T08:00:00Z
    const wechat::StagedFileMeta meta =
        wechat::parseStagedFileName(QStringLiteral("1761724800~张三~今天的晚霞.mp4"));

    QCOMPARE(meta.author, QStringLiteral("张三"));
    QCOMPARE(meta.title, QStringLiteral("今天的晚霞"));
    QCOMPARE(meta.uploadDate, QDate({2025, 10, 29}));
}

// 标题在最后一段，所以它自己带分隔符也只是并回标题。
void TstWeChatOutput::titleKeepsItsOwnSeparators()
{
    const wechat::StagedFileMeta meta =
        wechat::parseStagedFileName(QStringLiteral("1761724800~张三~a~b~c.mp4"));

    QCOMPARE(meta.author, QStringLiteral("张三"));
    QCOMPARE(meta.title, QStringLiteral("a~b~c"));
}

// 上游的 author 与 created_at 都可能为空（没有昵称、直播回放没给时间）。
// 空就是空，不填零值也不猜一个日期（sidecar 里缺字段整段省略）。
void TstWeChatOutput::missingFieldsAreOmittedNotInvented()
{
    // created_at 为空是"上游没给"，不是 1970-01-01。
    const wechat::StagedFileMeta noDate =
        wechat::parseStagedFileName(QStringLiteral("~张三~标题.mp4"));
    QVERIFY(!noDate.uploadDate.has_value());
    QCOMPARE(noDate.author, QStringLiteral("张三"));
    QCOMPARE(noDate.title, QStringLiteral("标题"));

    const wechat::StagedFileMeta zero =
        wechat::parseStagedFileName(QStringLiteral("0~张三~标题.mp4"));
    QVERIFY(!zero.uploadDate.has_value());

    const wechat::StagedFileMeta noAuthor =
        wechat::parseStagedFileName(QStringLiteral("1761724800~~标题.mp4"));
    QVERIFY(noAuthor.author.isEmpty());
    QCOMPARE(noAuthor.title, QStringLiteral("标题"));
    QCOMPARE(noAuthor.uploadDate, QDate({2025, 10, 29}));
}

// 用户自己往临时区丢文件、或上游改了模板：认不出就退回文件名本身当标题，
// 入库一条元数据少的，好过整条不入库。
void TstWeChatOutput::unparsableNameFallsBackToTheFileNameItself()
{
    const wechat::StagedFileMeta meta =
        wechat::parseStagedFileName(QStringLiteral("随手丢进来的视频.mp4"));

    QCOMPARE(meta.title, QStringLiteral("随手丢进来的视频"));
    QVERIFY(meta.author.isEmpty());
    QVERIFY(!meta.uploadDate.has_value());
}

// 上游把渲染结果按 235 字节截断（不切断 UTF-8 字符），截掉的一定是末尾的标题：
// 前两段字段仍然对得上，标题短一截也比整条认不出来好。
void TstWeChatOutput::truncatedNameStillYieldsTheLeadingFields()
{
    const wechat::StagedFileMeta meta = wechat::parseStagedFileName(
        QStringLiteral("1761724800~张三~这是一个被上游按字节数截断的很长很长的标题截.mp4"));

    QCOMPARE(meta.author, QStringLiteral("张三"));
    QVERIFY(meta.title.startsWith(QStringLiteral("这是一个被上游按字节数截断")));
    QCOMPARE(meta.uploadDate, QDate({2025, 10, 29}));
}

// 下载中是 .tmp，分段是 .part，封面是 .jpg，上游自己的库是 .db：一个都不能当产物入库。
void TstWeChatOutput::intermediateFilesAreNotProducts()
{
    QVERIFY(!wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/1761724800~张三~标题.mp4.tmp"))
                 .has_value());
    QVERIFY(!wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/abc123.part")).has_value());
    QVERIFY(!wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/封面.jpg")).has_value());
    QVERIFY(!wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/data.db")).has_value());

    QCOMPARE(wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/标题.mp4")),
             std::optional{MediaType::Video});
    // 大小写不敏感：扩展名是上游按 MIME 映射写的，但它改一次大小写不该让我们认不出来。
    QCOMPARE(wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/标题.MP4")),
             std::optional{MediaType::Video});
    QCOMPARE(wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/标题.mov")),
             std::optional{MediaType::Video});
}

void TstWeChatOutput::audioProductsAreAudio()
{
    QCOMPARE(wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/标题.mp3")),
             std::optional{MediaType::Audio});
    QCOMPARE(wechat::mediaTypeForStagedFile(QStringLiteral("C:/staging/标题.m4a")),
             std::optional{MediaType::Audio});
}

// 去重键跟着内容走，不跟文件名：同一批字节换个名字还是同一个键，
// 改一个字节就是另一条（spec 故事 21：同一条内容的多个版本共存为多条条目）。
void TstWeChatOutput::dedupeKeyFollowsTheContentNotTheName()
{
    QTemporaryDir staging;
    QVERIFY(staging.isValid());

    const QString first = writeStagedFile(staging.path(), QStringLiteral("a~b~第一个名字.mp4"), "payload");
    const QString second = writeStagedFile(staging.path(), QStringLiteral("c~d~第二个名字.mp4"), "payload");
    const QString third = writeStagedFile(staging.path(), QStringLiteral("e~f~第三个名字.mp4"), "payloae");
    QVERIFY(!first.isEmpty() && !second.isEmpty() && !third.isEmpty());

    const QString keyFirst = wechat::fileDedupeKey(first);
    QCOMPARE(keyFirst.size(), 16);
    QCOMPARE(keyFirst, wechat::fileDedupeKey(second));
    QVERIFY(keyFirst != wechat::fileDedupeKey(third));
    // 十六进制小写：它要进库文件名，大写会在 Windows 的大小写不敏感上制造"看着一样其实不同"的键。
    QVERIFY2(keyFirst == keyFirst.toLower(), qPrintable(keyFirst));
}

void TstWeChatOutput::dedupeKeyIsMissingWhenTheFileIsNotReadable()
{
    QVERIFY(wechat::fileDedupeKey(QStringLiteral("C:/definitely/not/here.mp4")).isEmpty());
    QVERIFY(wechat::fileDedupeKey(QString()).isEmpty());
}

void TstWeChatOutput::statusResponseSaysWhetherTheProxyIsUp()
{
    const QByteArray running = readFixture("api-status-running.json");
    QVERIFY(!running.isEmpty());
    const wechat::RuntimeStatus up = wechat::parseStatusResponse(running);
    QVERIFY(up.apiListening);
    QVERIFY(up.proxyListening);
    QCOMPARE(up.version, QStringLiteral("260907"));

    // 代理没起（proxy.enabled=false 那次实测录制）：API 活着也不能算代理在跑。
    const QByteArray proxyOff = readFixture("api-status-proxy-off.json");
    QVERIFY(!proxyOff.isEmpty());
    const wechat::RuntimeStatus down = wechat::parseStatusResponse(proxyOff);
    QVERIFY(down.apiListening);
    QVERIFY(!down.proxyListening);
}

// 轮询期间会读到连接失败、半截响应与 HTML 错误页：一律当"还没起来"，让轮询继续。
void TstWeChatOutput::garbageStatusResponseMeansNotUpYet()
{
    for (const QByteArray &garbage : {QByteArray(), QByteArray{"not json"}, QByteArray{"{}"},
                                      QByteArray{"{\"code\":0}"}}) {
        const wechat::RuntimeStatus status = wechat::parseStatusResponse(garbage);
        QVERIFY(!status.apiListening);
        QVERIFY(!status.proxyListening);
        QVERIFY(status.version.isEmpty());
    }
}

void TstWeChatOutput::certificateStatusCarriesThePem()
{
    const QByteArray json = readFixture("certificate-status-trusted.json");
    QVERIFY(!json.isEmpty());

    const wechat::CertificateStatus status = wechat::parseCertificateStatusResponse(json);
    QVERIFY(status.trusted);
    QCOMPARE(status.name, QStringLiteral("SunnyNet"));
    QVERIFY(status.pem.startsWith(QStringLiteral("-----BEGIN CERTIFICATE-----")));
    QVERIFY(status.pem.trimmed().endsWith(QStringLiteral("-----END CERTIFICATE-----")));
}

// 装进了根存储但不被信任时（组策略禁用、或另一张同名证书占位），再装一遍也没有用，
// 所以要与"没装"分开报。这条是把录制的那份翻成未受信，不是另一次录制。
void TstWeChatOutput::untrustedCertificateIsNotReportedAsTrusted()
{
    QJsonDocument document = QJsonDocument::fromJson(readFixture("certificate-status-trusted.json"));
    QJsonObject data = document.object().value(QStringLiteral("data")).toObject();
    data.insert(QStringLiteral("trusted"), false);
    QJsonObject root = document.object();
    root.insert(QStringLiteral("data"), data);

    const wechat::CertificateStatus status =
        wechat::parseCertificateStatusResponse(QJsonDocument(root).toJson());
    QVERIFY(!status.trusted);
    QVERIFY(!status.pem.isEmpty());

    // installed 为假时也一样：只认"又装了又被信任"。
    data.insert(QStringLiteral("installed"), false);
    data.insert(QStringLiteral("trusted"), true);
    root.insert(QStringLiteral("data"), data);
    QVERIFY(!wechat::parseCertificateStatusResponse(QJsonDocument(root).toJson()).trusted);
}

void TstWeChatOutput::portConflictGetsItsOwnSentence()
{
    // 上游起不来时把 Go 的原始错误打在 stderr 上（并阻塞等回车），这里只取特征串。
    const QString reason = wechat::startupFailureReason(
        QStringLiteral("failed to start API service: listen tcp 127.0.0.1:2022: "
                       "bind: Only one usage of each socket address"));

    QVERIFY(reason.contains(QStringLiteral("端口")));
    QVERIFY(!reason.contains(QStringLiteral("listen tcp")));
}

void TstWeChatOutput::unknownStartupFailureGetsAGenericReason()
{
    const QString reason = wechat::startupFailureReason(QStringLiteral("some brand new upstream text"));

    QVERIFY(!reason.isEmpty());
    QVERIFY(!reason.contains(QStringLiteral("some brand new upstream text")));
    // 空输出（进程被杀、什么都没来得及打印）也要有一句话，不能给用户一个空字符串。
    QVERIFY(!wechat::startupFailureReason(QString()).isEmpty());
}

// ui.md：文案两句封顶，禁贴后端原文与错误代码。
void TstWeChatOutput::translatedReasonsStayShortAndDoNotQuoteTheBackend()
{
    const QStringList reasons{
        wechat::startupFailureReason(QStringLiteral("bind: address already in use")),
        wechat::startupFailureReason(QStringLiteral("failed to configure proxy: access denied")),
        wechat::startupFailureReason(QStringLiteral("配置文件中存在不合法的字段")),
        wechat::startupFailureReason(QStringLiteral("who knows")),
    };

    for (const QString &reason : reasons) {
        QVERIFY(!reason.isEmpty());
        // 句号（中文与英文）加起来不超过两个：两句封顶。中文句号不能写 QLatin1Char('。')：
        // 它只收单字节 Latin-1，多字节字符字面量截出来的字节一个也数不到。
        const int sentences = reason.count(QStringLiteral("。")) + reason.count(QLatin1Char('.'));
        QVERIFY2(sentences <= 2, qPrintable(reason));
        QVERIFY(!reason.contains(QStringLiteral("bind:")));
        QVERIFY(!reason.contains(QStringLiteral("access denied")));
    }
}

QTEST_APPLESS_MAIN(TstWeChatOutput)
#include "tst_wechatoutput.moc"
