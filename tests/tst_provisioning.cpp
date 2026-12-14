#include <optional>

#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>

#include <QtTest>

#include <core/backendid.h>
#include <core/provisioning.h>

using namespace octograb;

namespace {

// 录制 fixture 的目录由 CMake 以 OCTOGRAB_FIXTURE_DIR 传进来，测试不联网、不复制文件。
QByteArray readFixture(const char *relativePath)
{
    QFile file{
        QDir{QStringLiteral(OCTOGRAB_FIXTURE_DIR)}.filePath(QString::fromUtf8(relativePath))};
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

// 给录制的发行信息补上测试文件的摘要。
QByteArray fixtureWithDigest(const char *path, const QByteArray &payload)
{
    QJsonObject release = QJsonDocument::fromJson(readFixture(path)).object();
    QJsonArray assets = release["assets"].toArray();
    const auto digest = QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
    for (auto asset : assets) {
        QJsonObject item = asset.toObject();
        item["digest"] = QStringLiteral("sha256:") + QString::fromLatin1(digest);
        asset = item;
    }
    release["assets"] = assets;
    return QJsonDocument(release).toJson();
}

class FakeTransfer : public HttpTransfer
{
    Q_OBJECT
public:
    explicit FakeTransfer(QObject *parent = nullptr)
        : HttpTransfer(parent)
    {
    }

    // 命中规则是「URL 里含这个子串」，按登记顺序找第一个命中的：
    // 发行版信息与实际资产是两个不同的 URL，用子串区分比按下标排队读得懂。
    void scriptResponse(const QString &urlContains, QByteArray payload, int progressSteps = 0)
    {
        m_responses.append(Response{urlContains, std::move(payload), QString(), progressSteps});
    }

    void scriptError(const QString &urlContains, QString error)
    {
        m_responses.append(Response{urlContains, QByteArray(), std::move(error), 0, false});
    }

    // 只应答一次的错误：命中即从脚本里摘掉，下一次同 URL 的请求落到后面的登记项。
    // 重试链要靠它编「第一次坏、第二次好」的剧本。
    void scriptErrorOnce(const QString &urlContains, QString error)
    {
        m_responses.append(Response{urlContains, QByteArray(), std::move(error), 0, true});
    }

    void get(const QUrl &url) override
    {
        m_requestedUrls.append(url);
        const QString text = url.toString();
        for (int index = 0; index < m_responses.size(); ++index) {
            const Response response = m_responses.at(index);
            if (!text.contains(response.urlContains))
                continue;
            if (response.once)
                m_responses.removeAt(index);
            if (response.error.isEmpty()) {
                // 分几步报进度：状态卡上的百分比是从这里来的，只报一次 100% 就验不到算得对不对。
                const auto total = static_cast<qint64>(response.payload.size());
                for (int step = 1; step <= response.progressSteps; ++step)
                    emit progressed(url, total * step / response.progressSteps, total);
                if (response.progressSteps == 0)
                    emit progressed(url, total, total);
                emit finished(url, response.payload, QString());
            } else {
                emit finished(url, QByteArray(), response.error);
            }
            return;
        }
        emit finished(url, QByteArray(), QStringLiteral("没有为这个 URL 备好 scripted 应答"));
    }

    const QList<QUrl> &requestedUrls() const { return m_requestedUrls; }

private:
    struct Response {
        QString urlContains;
        QByteArray payload;
        QString error;
        int progressSteps = 0;
        bool once = false;
    };

    QList<Response> m_responses;
    QList<QUrl> m_requestedUrls;
};

// 假探测：给了 immediate 就在 start() 里当场出答案（供给的请求随之立刻能发）；
// 不给就悬着，由测试调 resolve() 模拟"探测晚于供给请求到达"的赛跑。
class FakeProbe : public LinkProbe
{
    Q_OBJECT
public:
    explicit FakeProbe(std::optional<bool> immediate = std::nullopt)
        : m_immediate(immediate)
    {
    }

    void start() override
    {
        if (m_immediate.has_value())
            emit finished(*m_immediate);
    }

    void resolve(bool nativeReachable) { emit finished(nativeReachable); }

private:
    std::optional<bool> m_immediate;
};

void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
    file.close();
}

// 装出一个"已经装好了"的托管副本：可执行文件加清单。
void seedInstalled(const QString &root, BackendId backend, const QString &version)
{
    const QString directory = managedBackendDirectory(root, backend);
    QVERIFY(QDir().mkpath(directory));
    writeFile(QDir(directory).filePath(backend == BackendId::WxChannelsDownload
                                           ? QStringLiteral("wx_video_download.exe")
                                           : QStringLiteral("yt-dlp.exe")),
              "stub");
    QVERIFY(writeInstallManifest(directory,
                                 InstallManifest{version,
                                                 QDateTime{{2026, 10, 28}, {0, 0}},
                                                 QUrl{QStringLiteral("https://example.test/x")}}));
}

int countUrlsContaining(const FakeTransfer &transfer, const QString &needle)
{
    int count = 0;
    for (const QUrl &url : transfer.requestedUrls())
        if (url.toString().contains(needle))
            ++count;
    return count;
}

} // namespace

class TstProvisioning : public QObject
{
    Q_OBJECT

private slots:
    void picksWindowsExecutableFromRecordedYtDlpRelease();
    void picksUncompressedWindowsArchiveForWeChatBackend();
    void picksEssentialsZipFromRecordedFfmpegRelease();
    void releaseWithoutWindowsAssetYieldsNothing();
    void draftAndPrereleaseReleasesAreSkipped();
    void versionComparisonIsNumericPerSegment();
    void installManifestRoundTrips();
    void missingOrUnreadableManifestYieldsNothing();
    void managedDirectoryIsNamedAfterTheBackend();
    void collectNestedExecutableMovesBinUpAndClearsTopDirectory();
    void collectNestedExecutableIsNoOpOnFlatLayout();
    void collectNestedExecutableReportsMissingExecutable();

    void rescanReportsInstalledCopy();
    void rescanWithoutExecutableIsNotInstalled();
    void installWritesExecutableAndManifest();
    void refusesUnverifiedUpdates();
    void installOfArchivedBackendExtractsExecutable();
    void failedTransferLeavesReadableReason();
    void transientTransferFailureIsRetriedAndCanStillSucceed();
    void transientExhaustionSwitchesToMirrorAndCanSucceed();
    void bothDomainsExhaustTheirRetriesBeforeFailing();
    void permanentHttpErrorIsNotRetried();
    void mirrorPermanentErrorSwitchesToNative();
    void mirrorPermanentErrorAfterSwitchStillReturnsToNative();
    void domainSwitchRulesMakeNativeTheFinalArbiter();
    void transferErrorVocabularySplitsTransientFromPermanent();
    void mirrorUrlPrefixesTheWholeNativeUrl();
    void probeReachableKeepsSuppliesOnNativeUrls();
    void probeUnreachablePrefersMirrorUrls();
    void requestsHoldUntilProbeResolves();
    void pendingStartsMergeAndInstallWinsTheRace();
    void checkForUpdatesFlagsOnlyNewerRelease();
    void installMissingSkipsBackendsThatAlreadyHaveACopy();
    void downloadProgressReachesSupplyAsPercent();
};

// 录制的真实响应：yt-dlp 的 Windows 单文件资产叫 yt-dlp.exe。
// 断言里写死版本号与体积会随重录漂移，所以只断言"挑出来的是哪一个"。
void TstProvisioning::picksWindowsExecutableFromRecordedYtDlpRelease()
{
    const QByteArray json = readFixture("provisioning/yt-dlp-latest-release.json");
    QVERIFY(!json.isEmpty());

    const auto asset = pickReleaseAsset(json, BackendId::YtDlp);
    QVERIFY(asset.has_value());
    QVERIFY(asset->downloadUrl.toString().endsWith(QStringLiteral("/yt-dlp.exe")));
    QCOMPARE(asset->version, QStringLiteral("2026.10.26"));
    QVERIFY(asset->sizeBytes > 0);
}

// wx 后端的 Windows 资产是 zip 而不是单文件（2026-10-28 核实发行版资产表）。
// 两个 zip 里挑未压缩的那个：UPX 打包的可执行文件常被杀软误报，而这个后端还要提权装证书，
// 被隔离就整条路断掉——37MB 换掉这个失败模式是划算的。
void TstProvisioning::picksUncompressedWindowsArchiveForWeChatBackend()
{
    const QByteArray json = readFixture("provisioning/wxchannels-latest-release.json");
    QVERIFY(!json.isEmpty());

    const auto asset = pickReleaseAsset(json, BackendId::WxChannelsDownload);
    QVERIFY(asset.has_value());
    QVERIFY2(asset->downloadUrl.toString().contains(QStringLiteral("wx_video_download_safe_")),
             qPrintable(asset->downloadUrl.toString()));
    QVERIFY(asset->downloadUrl.toString().endsWith(QStringLiteral("_windows_x86_64.zip")));
    QCOMPARE(asset->version, QStringLiteral("v260907"));
}

// 只有别的平台的包时返回空：装错架构的二进制表现为"下载完了但跑不起来"，比直说没有更难查。
void TstProvisioning::releaseWithoutWindowsAssetYieldsNothing()
{
    const QByteArray json = QStringLiteral(R"({
        "tag_name": "2026.10.26",
        "assets": [
            {"name": "yt-dlp", "size": 3073072,
             "browser_download_url": "https://example.test/yt-dlp"},
            {"name": "yt-dlp_macos.zip", "size": 1,
             "browser_download_url": "https://example.test/yt-dlp_macos.zip"}
        ]
    })")
                                .toUtf8();

    QVERIFY(!pickReleaseAsset(json, BackendId::YtDlp).has_value());
}

void TstProvisioning::draftAndPrereleaseReleasesAreSkipped()
{
    const QByteArray draft = QStringLiteral(R"({
        "tag_name": "2026.11.01", "draft": true, "prerelease": false,
        "assets": [{"name": "yt-dlp.exe", "size": 1,
                    "browser_download_url": "https://example.test/yt-dlp.exe"}]
    })")
                                 .toUtf8();
    const QByteArray prerelease = QStringLiteral(R"({
        "tag_name": "2026.11.01", "draft": false, "prerelease": true,
        "assets": [{"name": "yt-dlp.exe", "size": 1,
                    "browser_download_url": "https://example.test/yt-dlp.exe"}]
    })")
                                      .toUtf8();

    QVERIFY(!pickReleaseAsset(draft, BackendId::YtDlp).has_value());
    QVERIFY(!pickReleaseAsset(prerelease, BackendId::YtDlp).has_value());
}

void TstProvisioning::versionComparisonIsNumericPerSegment()
{
    QVERIFY(isNewerVersion(QStringLiteral("2026.10.26"), QStringLiteral("2026.10.21")));
    // 字典序会答反：'2' < '9'。
    QVERIFY(isNewerVersion(QStringLiteral("2026.10.9"), QStringLiteral("2026.10.26")) == false);
    QVERIFY(isNewerVersion(QStringLiteral("v260907"), QStringLiteral("v260801")));
    QVERIFY(!isNewerVersion(QStringLiteral("2026.10.26"), QStringLiteral("2026.10.26")));
    // 段数不同：缺的段当 0。
    QVERIFY(isNewerVersion(QStringLiteral("2026.10.26.1"), QStringLiteral("2026.10.26")));
    QVERIFY(!isNewerVersion(QStringLiteral("2026.10.26"), QStringLiteral("2026.10.26.1")));
    // 认不出的格式不比：停在已装版本上，不误报有更新。
    QVERIFY(!isNewerVersion(QStringLiteral("rolling"), QStringLiteral("2026.10.26")));
    QVERIFY(!isNewerVersion(QStringLiteral("2026.10.26"), QString()));
    QVERIFY(!isNewerVersion(QString(), QStringLiteral("2026.10.26")));
}

void TstProvisioning::installManifestRoundTrips()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    const InstallManifest written{QStringLiteral("2026.10.26"),
                                  QDateTime{{2026, 10, 28}, {9, 30}},
                                  QUrl{QStringLiteral("https://example.test/yt-dlp.exe")}};
    QVERIFY(writeInstallManifest(temporary.path(), written));

    const auto read = readInstallManifest(temporary.path());
    QVERIFY(read.has_value());
    QCOMPARE(read->version, written.version);
    QCOMPARE(read->installedAt, written.installedAt);
    QCOMPARE(read->sourceUrl, written.sourceUrl);
}

void TstProvisioning::missingOrUnreadableManifestYieldsNothing()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QVERIFY(!readInstallManifest(temporary.path()).has_value());

    writeFile(QDir(temporary.path()).filePath(QStringLiteral("octograb-install.json")),
              "这不是 JSON");
    QVERIFY(!readInstallManifest(temporary.path()).has_value());
}

void TstProvisioning::managedDirectoryIsNamedAfterTheBackend()
{
    const QString root = QStringLiteral("R:/somewhere/backends");
    QCOMPARE(managedBackendDirectory(root, BackendId::YtDlp),
             QStringLiteral("R:/somewhere/backends/yt-dlp"));
    QCOMPARE(managedBackendDirectory(root, BackendId::WxChannelsDownload),
             QStringLiteral("R:/somewhere/backends/wx_channels_download"));
    QCOMPARE(managedBackendDirectory(root, BackendId::Ffmpeg),
             QStringLiteral("R:/somewhere/backends/ffmpeg"));
}

// ffmpeg 的 Windows 资产是 essentials 构建的 zip：full_build 两百多兆、多出来的编码器
// 一个也用不上，.7z 则 bsdtar 解不开。版本号是上游 tag 原文，照录照比。
void TstProvisioning::picksEssentialsZipFromRecordedFfmpegRelease()
{
    const QByteArray json = readFixture("provisioning/codexffmpeg-latest-release.json");
    QVERIFY(!json.isEmpty());

    const auto asset = pickReleaseAsset(json, BackendId::Ffmpeg);
    QVERIFY(asset.has_value());
    QCOMPARE(asset->version, QStringLiteral("9.0.2"));
    QVERIFY(asset->downloadUrl.toString().endsWith(QStringLiteral("-essentials_build.zip")));
}

// Gyan 的 zip 套一层顶层目录、executable 在顶层目录的 bin\ 里：解包完要搬上托管根、
// 再把顶层目录删掉，不然每次升级都在托管目录里积一个旧版本名的空壳。
void TstProvisioning::collectNestedExecutableMovesBinUpAndClearsTopDirectory()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString root = temporary.path();
    const QString top = QDir(root).filePath(QStringLiteral("ffmpeg-9.0.2-essentials_build"));
    const QString bin = QDir(top).filePath(QStringLiteral("bin"));
    QVERIFY(QDir().mkpath(bin));
    for (const QString &name : {QStringLiteral("ffmpeg.exe"), QStringLiteral("ffprobe.exe")}) {
        QFile file{QDir(bin).filePath(name)};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
    }
    QVERIFY(QDir().mkpath(QDir(top).filePath(QStringLiteral("doc"))));

    QVERIFY(collectNestedExecutable(root, QStringLiteral("ffmpeg.exe")));
    QVERIFY(QFileInfo::exists(QDir(root).filePath(QStringLiteral("ffmpeg.exe"))));
    QVERIFY(QFileInfo::exists(QDir(root).filePath(QStringLiteral("ffprobe.exe"))));
    QVERIFY(!QFileInfo::exists(top));
}

// wx 的 zip 是平的：executable 已经在根上时什么都不做。
void TstProvisioning::collectNestedExecutableIsNoOpOnFlatLayout()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString root = temporary.path();
    QFile file{QDir(root).filePath(QStringLiteral("wx_video_download.exe"))};
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("x");

    QVERIFY(collectNestedExecutable(root, QStringLiteral("wx_video_download.exe")));
    QVERIFY(QFileInfo::exists(QDir(root).filePath(QStringLiteral("wx_video_download.exe"))));
}

void TstProvisioning::collectNestedExecutableReportsMissingExecutable()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QVERIFY(!collectNestedExecutable(temporary.path(), QStringLiteral("ffmpeg.exe")));
}

void TstProvisioning::rescanReportsInstalledCopy()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    seedInstalled(temporary.path(), BackendId::YtDlp, QStringLiteral("2026.10.21"));

    FakeTransfer transfer;
    BackendProvisioner provisioner(temporary.path(), &transfer);
    provisioner.rescan();

    const BackendSupply supply = provisioner.supply(BackendId::YtDlp);
    QCOMPARE(supply.state, SupplyState::Ready);
    QCOMPARE(supply.installedVersion, QStringLiteral("2026.10.21"));
    QCOMPARE(supply.executablePath,
             managedBackendDirectory(temporary.path(), BackendId::YtDlp)
                 + QStringLiteral("/yt-dlp.exe"));
    QCOMPARE(provisioner.managedExecutable(BackendId::YtDlp), supply.executablePath);
    // 只读磁盘，不发网络请求。
    QVERIFY(transfer.requestedUrls().isEmpty());
}

// 清单说装了、文件却不在（被杀软隔离、被用户删了）：可用性认文件，不认清单。
void TstProvisioning::rescanWithoutExecutableIsNotInstalled()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    seedInstalled(temporary.path(), BackendId::YtDlp, QStringLiteral("2026.10.21"));
    QFile::remove(managedBackendDirectory(temporary.path(), BackendId::YtDlp)
                  + QStringLiteral("/yt-dlp.exe"));

    FakeTransfer transfer;
    BackendProvisioner provisioner(temporary.path(), &transfer);
    provisioner.rescan();

    const BackendSupply supply = provisioner.supply(BackendId::YtDlp);
    QCOMPARE(supply.state, SupplyState::NotInstalled);
    QVERIFY(supply.executablePath.isEmpty());
    QVERIFY(provisioner.managedExecutable(BackendId::YtDlp).isEmpty());
}

void TstProvisioning::refusesUnverifiedUpdates()
{
    for (const bool missing : {false, true}) {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        seedInstalled(root.path(), BackendId::YtDlp, QStringLiteral("2026.10.21"));
        FakeTransfer transfer;
        const char *fixture = "provisioning/yt-dlp-latest-release.json";
        transfer.scriptResponse("releases/latest", missing ? readFixture(fixture)
                                                          : fixtureWithDigest(fixture, "expected"));
        transfer.scriptResponse("/yt-dlp.exe", "incorrect");
        FakeProbe probe(false);
        BackendProvisioner provisioner(root.path(), &transfer, &probe);
        provisioner.rescan();
        const QString path = provisioner.managedExecutable(BackendId::YtDlp);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto original = file.readAll();
        file.close();
        provisioner.install(BackendId::YtDlp);
        QCOMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Failed);
        QCOMPARE(countUrlsContaining(transfer, "/yt-dlp.exe"), missing ? 0 : 2);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), original);
    }
}

void TstProvisioning::installWritesExecutableAndManifest()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), QByteArray("假的可执行文件字节"));

    BackendProvisioner provisioner(temporary.path(), &transfer);
    QSignalSpy spy(&provisioner, &BackendProvisioner::suppliesChanged);
    provisioner.install(BackendId::YtDlp);

    const BackendSupply supply = provisioner.supply(BackendId::YtDlp);
    QCOMPARE(supply.state, SupplyState::Ready);
    QCOMPARE(supply.installedVersion, QStringLiteral("2026.10.26"));
    QVERIFY(QFileInfo::exists(supply.executablePath));

    QFile written(supply.executablePath);
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), QByteArray("假的可执行文件字节"));

    const auto manifest = readInstallManifest(
        managedBackendDirectory(temporary.path(), BackendId::YtDlp));
    QVERIFY(manifest.has_value());
    QCOMPARE(manifest->version, QStringLiteral("2026.10.26"));
    QVERIFY(spy.count() >= 1);
}

// wx 的资产是 zip，装完要能在托管目录里找到那个 exe。解包用系统自带的 bsdtar
// （Windows 10 1803 起随系统，本程序的字体契约已经把下限抬到 Win11），不引第三方解压库。
void TstProvisioning::installOfArchivedBackendExtractsExecutable()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/wxchannels-latest-release.json",
                                              readFixture("provisioning/wx-windows-x86_64.zip")));
    transfer.scriptResponse(QStringLiteral("windows_x86_64.zip"),
                            readFixture("provisioning/wx-windows-x86_64.zip"));

    BackendProvisioner provisioner(temporary.path(), &transfer);
    provisioner.install(BackendId::WxChannelsDownload);

    const BackendSupply supply = provisioner.supply(BackendId::WxChannelsDownload);
    QCOMPARE(supply.state, SupplyState::Ready);
    QCOMPARE(supply.installedVersion, QStringLiteral("v260907"));
    QVERIFY2(QFileInfo::exists(supply.executablePath), qPrintable(supply.executablePath));
    QVERIFY(supply.executablePath.endsWith(QStringLiteral("/wx_video_download.exe")));

    // 解包出来的其它文件（上游附带的 config.yaml）留在原地：那是上游的默认配置，
    // 删了等于替用户做一次决定。但下载下来的 zip 本身不该留着。
    const QString directory = managedBackendDirectory(temporary.path(),
                                                     BackendId::WxChannelsDownload);
    QVERIFY(QFileInfo::exists(QDir(directory).filePath(QStringLiteral("config.yaml"))));
    QVERIFY(!QFileInfo::exists(QDir(directory).filePath(
        QStringLiteral("wx_video_download_safe_v260907_windows_x86_64.zip"))));
}

void TstProvisioning::failedTransferLeavesReadableReason()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptError(QStringLiteral("releases/latest"), QStringLiteral("连接被拒绝"));

    BackendProvisioner provisioner(temporary.path(), &transfer, /*probe=*/nullptr, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    // 传输失败现在会先重试：失败态要等退避跑完才落地。
    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Failed);
    const BackendSupply supply = provisioner.supply(BackendId::YtDlp);
    QCOMPARE(supply.state, SupplyState::Failed);
    QVERIFY(!supply.detail.isEmpty());
    QVERIFY(supply.executablePath.isEmpty());
    // 不允许镜像同时控制包和校验值。
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("yt-dlp/yt-dlp/releases/latest")), 3);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 0);
    // 失败不许留半个文件：下次 install 要能从干净状态重来。
    QVERIFY(!QFileInfo::exists(managedBackendDirectory(temporary.path(), BackendId::YtDlp)
                               + QStringLiteral("/yt-dlp.exe")));
}

// 上游单次间歇故障不该打死整次更新：GitHub 边缘的 504 重试一次，
// 第二次拿到字节就照常装成（票 11：实机同一天里 504 / 极慢 / 干净三种应答交替出现）。
void TstProvisioning::transientTransferFailureIsRetriedAndCanStillSucceed()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptErrorOnce(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 504"));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), QByteArray("假的可执行文件字节"));

    BackendProvisioner provisioner(temporary.path(), &transfer, /*probe=*/nullptr, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    // 重试挂在退避定时器上，install() 返回时第一次失败刚落地：等事件循环把重试跑完。
    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    QCOMPARE(provisioner.supply(BackendId::YtDlp).installedVersion,
             QStringLiteral("2026.10.26"));
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("/yt-dlp.exe")), 2);
}

// 重试是有界的，换域名只有一回：原生一直 504 就烧完预算切镜像，镜像也一直 504
// 才认输。两边各 3 次机会（ADR-0008），失败文案照旧给用户一句话。
void TstProvisioning::bothDomainsExhaustTheirRetriesBeforeFailing()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptError(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 504"));

    BackendProvisioner provisioner(temporary.path(), &transfer, /*probe=*/nullptr, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Failed);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("/yt-dlp.exe")), 6);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 3);
    QVERIFY(!provisioner.supply(BackendId::YtDlp).detail.isEmpty());
}

// 原生链路把瞬时预算烧完 → 切镜像、给一份全新预算（ADR-0008），镜像拿到字节就照常装成。
void TstProvisioning::transientExhaustionSwitchesToMirrorAndCanSucceed()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    // 镜像 URL 含整个原生 URL，规则要排在原生资产那条前面才轮得到它。
    transfer.scriptResponse(QStringLiteral("gh-proxy.com"), QByteArray("假的可执行文件字节"));
    transfer.scriptError(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 504"));

    FakeProbe probe(/*immediate=*/true);
    BackendProvisioner provisioner(temporary.path(), &transfer, &probe, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    // 原生 1+2 次烧完，镜像 1 次成功。
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 1);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("/yt-dlp.exe")), 4);
}

// 上游明确拒绝（404：发行版撤了）重试只是让用户白等：一次就认输。
void TstProvisioning::permanentHttpErrorIsNotRetried()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptError(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 404"));

    BackendProvisioner provisioner(temporary.path(), &transfer, /*probe=*/nullptr, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Failed);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("/yt-dlp.exe")), 1);
    // 原生的永久错误是上游真话：换镜像问到的还是同一个上游，不切（ADR-0008）。
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 0);
}

// 镜像答的永久错误是代理自己的话（公益代理的限流/拦截会以 4xx 冒出来），不可信：
// 切回原生再裁一轮，原生的裁决才是终审。
void TstProvisioning::mirrorPermanentErrorSwitchesToNative()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("https://api.github.com"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptError(QStringLiteral("gh-proxy.com"), QStringLiteral("HTTP 403"));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), QByteArray("假的可执行文件字节"));

    FakeProbe probe(/*immediate=*/false);
    BackendProvisioner provisioner(temporary.path(), &transfer, &probe, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 1);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("/yt-dlp.exe")), 2);
}

// 「只有原生的永久错误是永久的」（ADR-0008）对切过去的镜像同样成立：原生优先、
// 原生瞬时烧完切到镜像之后，镜像答的 403 仍是代理自己的话，要切回原生终审——
// 哪怕原生那边已经烧完过一份预算。每阶段至多两次跨链路跳转，不会打乒乓。
void TstProvisioning::mirrorPermanentErrorAfterSwitchStillReturnsToNative()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptError(QStringLiteral("gh-proxy.com"), QStringLiteral("HTTP 403"));
    transfer.scriptErrorOnce(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 504"));
    transfer.scriptErrorOnce(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 504"));
    transfer.scriptErrorOnce(QStringLiteral("/yt-dlp.exe"), QStringLiteral("HTTP 504"));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), QByteArray("假的可执行文件字节"));

    FakeProbe probe(/*immediate=*/true);
    BackendProvisioner provisioner(temporary.path(), &transfer, &probe, nullptr,
                                   /*retryBackoffMs=*/1);
    provisioner.install(BackendId::YtDlp);

    QTRY_COMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    // 原生资产 504 ×3 → 镜像资产 403 ×1（永久，不重试）→ 回原生 ×1 成功。
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 1);
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("/yt-dlp.exe")), 5);
}

// 重试策略认的错误词汇：NetworkTransfer 把非 2xx 报成 "HTTP <status>"，
// 其余是传输层错误串。哪些值得重试由这个函数定，钉死在这里。
void TstProvisioning::transferErrorVocabularySplitsTransientFromPermanent()
{
    QVERIFY(isTransientTransferError(QStringLiteral("HTTP 504")));
    QVERIFY(isTransientTransferError(QStringLiteral("HTTP 502")));
    QVERIFY(isTransientTransferError(QStringLiteral("HTTP 429")));
    QVERIFY(isTransientTransferError(QStringLiteral("HTTP 408")));
    QVERIFY(!isTransientTransferError(QStringLiteral("HTTP 404")));
    QVERIFY(!isTransientTransferError(QStringLiteral("HTTP 403")));
    // 传输层错误（连接被拒绝、远端关连接……）天性间歇，一律值得再试。
    QVERIFY(isTransientTransferError(QStringLiteral("Connection refused")));
}

// 换链路的裁决规则（ADR-0008）：原生是终审，镜像的永久错误永远回原生再裁一轮。
// switchCount 封顶 2、第二跳必落原生，钉死不打乒乓。
void TstProvisioning::domainSwitchRulesMakeNativeTheFinalArbiter()
{
    // 原生瞬时烧完预算、还没换过 → 换去镜像。
    QVERIFY(shouldSwitchDomain(/*onNative=*/true, /*transient=*/true, /*switchCount=*/0));
    // 原生的永久错误是上游真话：一次认输，不换。
    QVERIFY(!shouldSwitchDomain(/*onNative=*/true, /*transient=*/false, /*switchCount=*/0));
    QVERIFY(!shouldSwitchDomain(/*onNative=*/true, /*transient=*/false, /*switchCount=*/1));
    // 原生瞬时烧完但已经换过一次（从镜像切回来的）→ 两边都输，终局。
    QVERIFY(!shouldSwitchDomain(/*onNative=*/true, /*transient=*/true, /*switchCount=*/1));
    // 镜像优先开局、瞬时烧完 → 换去原生（原生还没试过）。
    QVERIFY(shouldSwitchDomain(/*onNative=*/false, /*transient=*/true, /*switchCount=*/0));
    // 从原生切过来的镜像、瞬时烧完 → 原生已试过，两边都输，终局。
    QVERIFY(!shouldSwitchDomain(/*onNative=*/false, /*transient=*/true, /*switchCount=*/1));
    // 镜像的永久错误不可信 → 回原生终审，哪怕已经换过一次；第二跳封顶。
    QVERIFY(shouldSwitchDomain(/*onNative=*/false, /*transient=*/false, /*switchCount=*/0));
    QVERIFY(shouldSwitchDomain(/*onNative=*/false, /*transient=*/false, /*switchCount=*/1));
    QVERIFY(!shouldSwitchDomain(/*onNative=*/false, /*transient=*/false, /*switchCount=*/2));
}

// 镜像拼法（ADR-0008）：前缀 + 完整原生 URL，api 与资产一个规则，实测代理内部自己跟 302。
void TstProvisioning::mirrorUrlPrefixesTheWholeNativeUrl()
{
    QCOMPARE(mirrorUrl(QUrl(QStringLiteral(
                   "https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest")))
                 .toString(),
             QStringLiteral("https://gh-proxy.com/https://api.github.com/repos/yt-dlp/"
                            "yt-dlp/releases/latest"));
    QCOMPARE(mirrorUrl(QUrl(QStringLiteral(
                   "https://github.com/yt-dlp/yt-dlp/releases/download/2026.10.26/yt-dlp.exe")))
                 .toString(),
             QStringLiteral("https://gh-proxy.com/https://github.com/yt-dlp/yt-dlp/releases/"
                            "download/2026.10.26/yt-dlp.exe"));
}

// 探测通 → 全程原生域名（ADR-0008：探测只定先试谁，通就是原生优先）。
void TstProvisioning::probeReachableKeepsSuppliesOnNativeUrls()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), QByteArray("假的可执行文件字节"));
    FakeProbe probe(/*immediate=*/true);

    BackendProvisioner provisioner(temporary.path(), &transfer, &probe);
    provisioner.install(BackendId::YtDlp);

    QCOMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    QVERIFY(!transfer.requestedUrls().isEmpty());
    for (const QUrl &url : transfer.requestedUrls())
        QVERIFY2(!url.toString().contains(QStringLiteral("gh-proxy.com")),
                 qPrintable(url.toString()));
}

// 探测不通时仅下载资产走镜像，发行版查询和清单保持原生 URL。
// （出处记的是"从哪个上游装的"，不是"走的哪条链路"）。
void TstProvisioning::probeUnreachablePrefersMirrorUrls()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("https://api.github.com"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptResponse(QStringLiteral("gh-proxy.com/https://github.com"),
                            QByteArray("假的可执行文件字节"));
    FakeProbe probe(/*immediate=*/false);

    BackendProvisioner provisioner(temporary.path(), &transfer, &probe);
    provisioner.install(BackendId::YtDlp);

    QCOMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    QVERIFY(!transfer.requestedUrls().isEmpty());
    for (const QUrl &url : transfer.requestedUrls()) {
        if (url.path().endsWith(QStringLiteral("/releases/latest")))
            QCOMPARE(url.host(), QStringLiteral("api.github.com"));
        else
            QCOMPARE(url.host(), QStringLiteral("gh-proxy.com"));
    }

    const auto manifest =
        readInstallManifest(managedBackendDirectory(temporary.path(), BackendId::YtDlp));
    QVERIFY(manifest.has_value());
    QCOMPARE(manifest->sourceUrl.toString(),
             QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/download/"
                            "2026.10.26/yt-dlp.exe"));
}

// 启动时 installMissing/checkForUpdates 与探测存在赛跑（ADR-0008）：探测没出结果之前
// 一个请求都不发，出结果那一刻按首选域名把压着的请求全发出去。
void TstProvisioning::requestsHoldUntilProbeResolves()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    FakeProbe probe; // 悬着不出答案

    BackendProvisioner provisioner(temporary.path(), &transfer, &probe);
    provisioner.checkForUpdates();
    QVERIFY(transfer.requestedUrls().isEmpty());

    probe.resolve(/*nativeReachable=*/false);

    // 三个托管后端的发行版查询一起落地，全走官方 API。应答没备好不要紧：
    // 这里断言的是"发了哪些 URL"，重试的定时器随测试对象析构，不会漏进别的用例。
    QCOMPARE(transfer.requestedUrls().size(), 3);
    for (const QUrl &url : transfer.requestedUrls()) {
        if (url.path().endsWith(QStringLiteral("/releases/latest")))
            QCOMPARE(url.host(), QStringLiteral("api.github.com"));
        else
            QCOMPARE(url.host(), QStringLiteral("gh-proxy.com"));
    }
}

// 赛跑的合并规则（ADR-0008 门控）：探测窗口里 checkForUpdates 先压进来，
// 用户又点了 install——同一后端只压一条、装的那份诉求优先，探测出结果后
// 只发一次请求，且按「装」走完下载。
void TstProvisioning::pendingStartsMergeAndInstallWinsTheRace()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), QByteArray("假的可执行文件字节"));
    FakeProbe probe; // 悬着不出答案

    BackendProvisioner provisioner(temporary.path(), &transfer, &probe);
    provisioner.checkForUpdates(); // 三个后端全压进来（isInstall=false）
    provisioner.install(BackendId::YtDlp); // 合并成 isInstall=true，不新增一条
    QVERIFY(transfer.requestedUrls().isEmpty());

    probe.resolve(/*nativeReachable=*/true);

    // yt-dlp 的发行版查询只发了一次，且走的是「装」：资产下载发生了、副本装成了。
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("yt-dlp/yt-dlp/releases/latest")), 1);
    QCOMPARE(provisioner.supply(BackendId::YtDlp).state, SupplyState::Ready);
    QVERIFY(QFileInfo::exists(provisioner.supply(BackendId::YtDlp).executablePath));
    // 原生优先：全程没碰镜像。
    QCOMPARE(countUrlsContaining(transfer, QStringLiteral("gh-proxy.com")), 0);
}

void TstProvisioning::checkForUpdatesFlagsOnlyNewerRelease()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    seedInstalled(temporary.path(), BackendId::YtDlp, QStringLiteral("2026.10.21"));
    seedInstalled(temporary.path(), BackendId::WxChannelsDownload, QStringLiteral("v260907"));

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("yt-dlp/yt-dlp/releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              QByteArray("假的可执行文件字节")));
    transfer.scriptResponse(QStringLiteral("wx_channels_download/releases/latest"),
                            fixtureWithDigest("provisioning/wxchannels-latest-release.json",
                                              readFixture("provisioning/wx-windows-x86_64.zip")));

    BackendProvisioner provisioner(temporary.path(), &transfer);
    provisioner.rescan();
    provisioner.checkForUpdates();

    const BackendSupply ytdlp = provisioner.supply(BackendId::YtDlp);
    QCOMPARE(ytdlp.state, SupplyState::UpdateAvailable);
    QCOMPARE(ytdlp.installedVersion, QStringLiteral("2026.10.21"));
    QCOMPARE(ytdlp.latestVersion, QStringLiteral("2026.10.26"));

    // 已经是最新的那一个不动：升级检查不该把好好的后端说成有待办。
    const BackendSupply wx = provisioner.supply(BackendId::WxChannelsDownload);
    QCOMPARE(wx.state, SupplyState::Ready);
    QCOMPARE(wx.latestVersion, QStringLiteral("v260907"));
}

void TstProvisioning::installMissingSkipsBackendsThatAlreadyHaveACopy()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    seedInstalled(temporary.path(), BackendId::YtDlp, QStringLiteral("2026.10.21"));

    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/wxchannels-latest-release.json",
                                              readFixture("provisioning/wx-windows-x86_64.zip")));
    transfer.scriptResponse(QStringLiteral("windows_x86_64.zip"),
                            readFixture("provisioning/wx-windows-x86_64.zip"));

    BackendProvisioner provisioner(temporary.path(), &transfer);
    provisioner.rescan();
    provisioner.installMissing();

    for (const QUrl &url : transfer.requestedUrls())
        QVERIFY2(!url.toString().contains(QStringLiteral("yt-dlp")), qPrintable(url.toString()));
    QCOMPARE(provisioner.supply(BackendId::WxChannelsDownload).state, SupplyState::Ready);
    // 已有的副本一个字节都没被碰过。
    QCOMPARE(provisioner.supply(BackendId::YtDlp).installedVersion,
             QStringLiteral("2026.10.21"));
}

// 下载中这一段要能被界面看见：37MB 的资产下到 100% 之后还要解包一会儿，
// 全程只显示一个状态像是卡死了。假件同步应答，所以断言的是"过程中出现过哪些状态与百分比"。
void TstProvisioning::downloadProgressReachesSupplyAsPercent()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    const QByteArray payload(1000, 'x');
    FakeTransfer transfer;
    transfer.scriptResponse(QStringLiteral("releases/latest"),
                            fixtureWithDigest("provisioning/yt-dlp-latest-release.json",
                                              payload));
    transfer.scriptResponse(QStringLiteral("/yt-dlp.exe"), payload, /*progressSteps=*/4);

    BackendProvisioner provisioner(temporary.path(), &transfer);

    QList<int> seenPercents;
    QList<SupplyState> seenStates;
    QObject::connect(&provisioner, &BackendProvisioner::suppliesChanged, [&] {
        const BackendSupply supply = provisioner.supply(BackendId::YtDlp);
        seenPercents.append(supply.percent);
        seenStates.append(supply.state);
    });

    provisioner.install(BackendId::YtDlp);

    QVERIFY(seenStates.contains(SupplyState::Checking));
    QVERIFY(seenStates.contains(SupplyState::Downloading));
    QVERIFY(seenStates.contains(SupplyState::Ready));
    QVERIFY(seenPercents.contains(25));
    QVERIFY(seenPercents.contains(50));
    QVERIFY(seenPercents.contains(100));
    // 收尾之后不留一个"100%"在卡上：那是上一次下载的遗迹。
    QCOMPARE(provisioner.supply(BackendId::YtDlp).percent, -1);
}

QTEST_GUILESS_MAIN(TstProvisioning)

#include "tst_provisioning.moc"
