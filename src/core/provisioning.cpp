#include <core/provisioning.h>

#include <functional>

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

namespace octograb {

namespace {

// 一次传输失败之后最多再试几次。对着真网里的间歇窗口取值：实测同一条资产 URL
// 在几分钟里 504 / 极慢 / 干净三种应答交替，两次重试够跨过大多数坏的那一抽（票 11）。
constexpr int kMaxTransferRetries = 2;

// 托管的三个供给与它们的上游发行源。douyin-downloader 不在这张表里：它由用户自备
// （ADR-0003），环境检测在 douyinenvironment.h。这张表的顺序就是状态卡的顺序。
// ffmpeg 排在 yt-dlp 后面：它不是下载后端，是 yt-dlp 合并多流视频的依赖（backendid.h），
// 供给与升级跟着这套机制走，界面上挂在 yt-dlp 那张卡上说。
struct ManagedBackend {
    BackendId id;
    QString repository;
    QString executableName;
};

const QList<ManagedBackend> &managedBackends()
{
    static const QList<ManagedBackend> kBackends{
        ManagedBackend{BackendId::YtDlp,
                       QStringLiteral("yt-dlp/yt-dlp"),
                       QStringLiteral("yt-dlp.exe")},
        ManagedBackend{BackendId::Ffmpeg,
                       QStringLiteral("GyanD/codexffmpeg"),
                       QStringLiteral("ffmpeg.exe")},
        ManagedBackend{BackendId::WxChannelsDownload,
                       QStringLiteral("ltaoo/wx_channels_download"),
                       QStringLiteral("wx_video_download.exe")},
    };
    return kBackends;
}

const ManagedBackend *descriptorFor(BackendId backend)
{
    for (const ManagedBackend &candidate : managedBackends()) {
        if (candidate.id == backend)
            return &candidate;
    }
    return nullptr;
}

// 校验值来自官方 API，不能让下载镜像同时提供校验值。
QUrl nativeReleaseUrl(const ManagedBackend &descriptor)
{
    return QUrl(QStringLiteral("https://api.github.com/repos/%1/releases/latest")
                    .arg(descriptor.repository));
}

// 按当前链路把一个原生 URL 变成实际要请求的那一个：镜像加前缀，原样则透传。
QUrl linkUrl(bool usingMirror, const QUrl &nativeUrl)
{
    return usingMirror ? mirrorUrl(nativeUrl) : nativeUrl;
}

// 资产名的判定，按偏好顺序排。前一条命中就用它，不再往下看。
//
// 不用通配模式串而用一串谓词：这几个上游的资产命名各有各的历史（yt-dlp 的 Windows
// 单文件干脆就叫 yt-dlp.exe，与那个没有扩展名的 Linux 版只差一个后缀；wx 后端的名字里
// 嵌着版本号与架构；ffmpeg 上游同一次发行里 zip 与 7z、essentials 与 full 并存），
// 一张模式表要么写得比谓词长，要么漏掉一个变体。
QList<std::function<bool(const QString &)>> assetMatchers(BackendId backend)
{
    switch (backend) {
    case BackendId::YtDlp:
        return {
            // 精确等于：yt-dlp_x86.exe（32 位）与 yt-dlp.exe.sig 都不能要。
            [](const QString &name) { return name == QLatin1StringView{"yt-dlp.exe"}; },
        };
    case BackendId::WxChannelsDownload:
        return {
            // 优先未压缩的那个（资产名里带 _safe_）：UPX 打包的可执行文件常被杀软误报，
            // 而这个后端还要提权装证书，被隔离就整条路断掉。37MB 换掉这个失败模式划算。
            [](const QString &name) {
                return name.startsWith(QLatin1StringView{"wx_video_download_safe_"})
                       && name.endsWith(QLatin1StringView{"_windows_x86_64.zip"});
            },
            // 上游哪天不出 safe 版了，退回压缩过的那个，而不是直接说没有。
            [](const QString &name) {
                return name.startsWith(QLatin1StringView{"wx_video_download_"})
                       && name.endsWith(QLatin1StringView{"_windows_x86_64.zip"});
            },
        };
    case BackendId::Ffmpeg:
        return {
            // 后缀钉死 essentials 的 zip：同发行版里还有 full_build（250MB+，多出的编码器
            // 合并用不上）与 .7z（bsdtar 解不开）。essentials 里的 ffmpeg/ffprobe 是静态构建，
            // 搬出 bin\ 也不缺兄弟文件。
            [](const QString &name) {
                return name.endsWith(QLatin1StringView{"-essentials_build.zip"});
            },
        };
    case BackendId::DouyinDownloader:
        break;
    }
    return {};
}

QString manifestFilePath(const QString &backendDirectory)
{
    return QDir(backendDirectory).filePath(QStringLiteral("octograb-install.json"));
}

// 解包工具。系统自带的 %SystemRoot%\System32\tar.exe 是 bsdtar（libarchive），认 zip。
//
// 不按 PATH 找：PATH 上可能有 Git for Windows / MSYS 带来的 GNU tar，它既解不了 zip，
// 还会把 "C:" 当成远程主机名（实测报 `Cannot connect to C: resolve failed`）——而本进程
// 从这类 shell 里被启动时，PATH 上排在 System32 前面的就是它。
// 只有 System32 里那个不在时才退回 PATH：那时机器已经是 Windows 10 1803 之前的形态，
// 本程序的字体契约早就跑不起来了，尽力一试好过直接放弃。
QString findArchiveTool()
{
    const QString systemRoot =
        qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"));
    const QString system32 = QDir(systemRoot).filePath(QStringLiteral("System32"));
    const QString bundled = QStandardPaths::findExecutable(QStringLiteral("tar"), {system32});
    if (!bundled.isEmpty())
        return bundled;
    return QStandardPaths::findExecutable(QStringLiteral("tar"));
}

// 先写临时名再换过去：写一半就断（磁盘满、被杀软拦）会留下一个看着像装好了的文件，
// 而"文件在不在"正是可用性的判据。
bool writeAtomically(const QString &targetPath, const QByteArray &content)
{
    QSaveFile file(targetPath);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "写不出来:" << targetPath << file.errorString();
        return false;
    }
    if (file.write(content) != content.size()) {
        qWarning() << "没写完:" << targetPath << file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        qWarning() << "落不了盘:" << targetPath << file.errorString();
        return false;
    }
    return true;
}

// 版本号拆成数字段。认不出数字就整条比较作废：上游改版本号格式时这里退化成"不比"，
// 状态卡停在已装版本上，好过按字典序把 2026.10.9 判成比 2026.10.26 新。
bool numericSegments(const QString &version, QList<qint64> &segments)
{
    QString text = version.trimmed();
    if (text.startsWith(QLatin1Char('v')) || text.startsWith(QLatin1Char('V')))
        text.remove(0, 1);
    if (text.isEmpty())
        return false;

    segments.clear();
    const QStringList parts = text.split(QLatin1Char('.'));
    for (const QString &part : parts) {
        bool ok = false;
        const qint64 value = part.toLongLong(&ok);
        if (!ok || value < 0)
            return false;
        segments.append(value);
    }
    return !segments.isEmpty();
}

} // namespace

bool isTransientTransferError(const QString &transferError)
{
    // 词汇的生产者是 NetworkTransfer：非 2xx 报 "HTTP <status>"，其余是传输层错误串。
    if (!transferError.startsWith(QLatin1StringView{"HTTP "}))
        return true;
    const int status = transferError.mid(5).toInt();
    return status >= 500 || status == 429 || status == 408;
}

QUrl mirrorUrl(const QUrl &nativeUrl)
{
    return QUrl(QStringLiteral("https://gh-proxy.com/") + nativeUrl.toString());
}

bool shouldSwitchDomain(bool onNative, bool transientError, int switchCount)
{
    // 见头文件声明。原生是终审：它的永久错误不换、它的瞬时预算只在没换过时才换来一次镜像。
    if (onNative)
        return transientError && switchCount == 0;
    // 镜像的永久错误永远回原生再裁一轮（switchCount 封顶 2，第二跳必落原生，无乒乓）；
    // 镜像的瞬时烧完只在原生还没试过（镜像优先开局）时换去原生，否则两边都输、终局。
    return transientError ? switchCount == 0 : switchCount < 2;
}

std::optional<ReleaseAsset> pickReleaseAsset(const QByteArray &releaseJson, BackendId backend)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(releaseJson, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return std::nullopt;

    const QJsonObject release = document.object();
    // draft 与 prerelease 是上游还没宣布的版本，自动升级不该抢在用户前面。
    if (release.value(QStringLiteral("draft")).toBool()
        || release.value(QStringLiteral("prerelease")).toBool())
        return std::nullopt;

    const QString tag = release.value(QStringLiteral("tag_name")).toString();
    if (tag.isEmpty())
        return std::nullopt;

    const QList<std::function<bool(const QString &)>> matchers = assetMatchers(backend);
    if (matchers.isEmpty())
        return std::nullopt;

    const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
    for (const auto &matches : matchers) {
        for (const QJsonValue &value : assets) {
            const QJsonObject asset = value.toObject();
            if (!matches(asset.value(QStringLiteral("name")).toString()))
                continue;
            const QUrl url{asset.value(QStringLiteral("browser_download_url")).toString()};
            const auto *descriptor = descriptorFor(backend);
            if (!descriptor || !url.isValid() || url.scheme() != QStringLiteral("https")
                || url.host() != QStringLiteral("github.com")
                || !url.path().startsWith(QStringLiteral("/%1/releases/download/")
                                              .arg(descriptor->repository), Qt::CaseInsensitive)
                || url.fileName() != asset.value(QStringLiteral("name")).toString())
                continue;
            return ReleaseAsset{
                tag,
                url,
                static_cast<qint64>(asset.value(QStringLiteral("size")).toDouble()),
                asset.value(QStringLiteral("digest")).toString(),
            };
        }
    }
    return std::nullopt;
}

bool isNewerVersion(const QString &candidate, const QString &current)
{
    QList<qint64> candidateSegments;
    QList<qint64> currentSegments;
    if (!numericSegments(candidate, candidateSegments)
        || !numericSegments(current, currentSegments))
        return false;

    const qsizetype count = qMax(candidateSegments.size(), currentSegments.size());
    for (qsizetype index = 0; index < count; ++index) {
        const qint64 left = index < candidateSegments.size() ? candidateSegments.at(index) : 0;
        const qint64 right = index < currentSegments.size() ? currentSegments.at(index) : 0;
        if (left != right)
            return left > right;
    }
    return false;
}

std::optional<InstallManifest> readInstallManifest(const QString &backendDirectory)
{
    QFile file(manifestFilePath(backendDirectory));
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;

    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return std::nullopt;

    const QJsonObject object = document.object();
    InstallManifest manifest;
    manifest.version = object.value(QStringLiteral("version")).toString();
    manifest.installedAt =
        QDateTime::fromString(object.value(QStringLiteral("installedAt")).toString(),
                              Qt::ISODate);
    manifest.sourceUrl = QUrl(object.value(QStringLiteral("sourceUrl")).toString());
    if (manifest.version.isEmpty())
        return std::nullopt;
    return manifest;
}

bool writeInstallManifest(const QString &backendDirectory, const InstallManifest &manifest)
{
    if (!QDir().mkpath(backendDirectory))
        return false;

    QJsonObject object;
    object.insert(QStringLiteral("version"), manifest.version);
    object.insert(QStringLiteral("installedAt"),
                  manifest.installedAt.toString(Qt::ISODate));
    object.insert(QStringLiteral("sourceUrl"), manifest.sourceUrl.toString());

    return writeAtomically(manifestFilePath(backendDirectory),
                           QJsonDocument(object).toJson(QJsonDocument::Indented));
}

QString defaultBackendRoot()
{
    // 全项目唯一一处推导托管落点。日后要落"统一后端根目录"那个决定，改这里就够。
    // 库目录不在根里、也不该搬进来：清空后端根目录的风险面不该包含用户的下载物。
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return QDir(base).filePath(QStringLiteral("backends"));
}

QString managedBackendDirectory(const QString &backendRoot, BackendId backend)
{
    // 不托管的后端在托管根里没有目录。返回空串而不是编一个名字：
    // 拿空串去 mkpath 会失败，编出来的目录会被当成"装过了"。
    if (!descriptorFor(backend))
        return {};
    return QDir(backendRoot).filePath(backendName(backend));
}

BackendProvisioner::BackendProvisioner(QString backendRoot,
                                       HttpTransfer *transfer,
                                       LinkProbe *probe,
                                       QObject *parent,
                                       int retryBackoffMs)
    : QObject(parent), m_backendRoot(std::move(backendRoot)), m_transfer(transfer),
      m_probe(probe), m_retryBackoffMs(retryBackoffMs)
{
    for (const ManagedBackend &backend : managedBackends()) {
        BackendSupply supply;
        supply.backend = backend.id;
        m_supplies.append(supply);
        m_jobs.append(Job{});
    }

    if (m_probe) {
        m_probeResolved = false;
        connect(m_probe, &LinkProbe::finished, this, [this](bool nativeReachable) {
            m_nativePreferred = nativeReachable;
            m_probeResolved = true;
            qInfo() << "链路探测:"
                    << (nativeReachable ? "原生可达，原生优先" : "原生不可达，镜像优先");
            // 把探测期间压着的启动请求按序补发。拿一份再清：补发途中不会有新积压
            // （m_probeResolved 已置真），但先清后发能防补发链里的意外重入积出环来。
            const QList<PendingStart> pending = m_pendingStarts;
            m_pendingStarts.clear();
            for (const PendingStart &start : pending)
                startReleaseQuery(start.backend, start.isInstall);
        });
        m_probe->start();
    }

    connect(m_transfer, &HttpTransfer::finished, this, [this](const QUrl &url,
                                                              const QByteArray &payload,
                                                              const QString &error) {
        const int index = jobIndexForUrl(url);
        if (index < 0)
            return;
        const BackendId backend = m_supplies.at(index).backend;
        if (!error.isEmpty()) {
            Job &job = m_jobs[index];
            const bool transientError = isTransientTransferError(error);
            // 间歇故障再试一次：退避随次数拉长（1x、3x），job 保持在飞，
            // 卡上停在检查中/下载中，重试那一下不会像是没点上。
            if (transientError && job.attempts < kMaxTransferRetries) {
                ++job.attempts;
                qWarning() << "供给请求失败，重试:" << url.toString() << error;
                const int delay = m_retryBackoffMs * job.attempts;
                QTimer::singleShot(delay, this, [this, url] { m_transfer->get(url); });
                return;
            }
            // 预算烧完（瞬时）或一次认输（永久）：换不换链路由纯函数裁决（ADR-0008）。
            if (url == job.assetUrl
                && shouldSwitchDomain(!job.usingMirror, transientError, job.switchCount)) {
                switchDomain(index);
                return;
            }
            qWarning() << "供给请求失败:" << url.toString() << error;
            fail(backend,
                 QStringLiteral("没能从上游取到 %1。检查网络之后再试一次。")
                     .arg(backendName(backend)));
            return;
        }
        if (url == m_jobs.at(index).assetUrl)
            finishInstall(backend, payload, m_jobs.at(index).asset);
        else
            applyRelease(backend, payload);
    });

    connect(m_transfer,
            &HttpTransfer::progressed,
            this,
            [this](const QUrl &url, qint64 receivedBytes, qint64 totalBytes) {
                const int index = jobIndexForUrl(url);
                // 只有资产那一次请求的进度算下载进度；查发行版信息那一步几 KB，报出来只是抖动。
                if (index < 0 || url != m_jobs.at(index).assetUrl)
                    return;
                BackendSupply &supply = m_supplies[index];
                supply.percent = totalBytes > 0
                                     ? static_cast<int>(receivedBytes * 100 / totalBytes)
                                     : -1;
                supply.downloadSizeBytes = totalBytes;
                emit suppliesChanged();
            });
}

const QString &BackendProvisioner::backendRoot() const
{
    return m_backendRoot;
}

QList<BackendSupply> BackendProvisioner::supplies() const
{
    return m_supplies;
}

BackendSupply BackendProvisioner::supply(BackendId backend) const
{
    const int index = supplyIndex(backend);
    return index < 0 ? BackendSupply{} : m_supplies.at(index);
}

QString BackendProvisioner::managedExecutable(BackendId backend) const
{
    return supply(backend).executablePath;
}

void BackendProvisioner::rescan()
{
    for (int index = 0; index < m_supplies.size(); ++index) {
        // 有一次安装在飞就不动它：那时候磁盘上是半个文件，按磁盘重算会把状态算错。
        if (m_jobs.at(index).active)
            continue;

        BackendSupply &supply = m_supplies[index];
        const QString directory = managedBackendDirectory(m_backendRoot, supply.backend);
        if (directory.isEmpty())
            continue;

        const QString executable = managedExecutablePath(supply.backend);
        // 可用性认文件，不认清单说了什么：清单在、文件被杀软隔离了是最常见的一种坏法。
        supply.executablePath = QFileInfo::exists(executable) ? executable : QString();
        // 版本只有清单这一个来源。读不懂就说不出是哪一版，那时状态卡省掉版本这一段
        // （ui.md：缺字段整段省略，不显示"未知"），recomputeState 会把它算成有待办。
        const auto manifest = readInstallManifest(directory);
        supply.installedVersion = manifest ? manifest->version : QString();

        supply.state = SupplyState::Ready;
        supply.detail.clear();
        supply.percent = -1;
        recomputeState(supply);
    }
    emit suppliesChanged();
}

void BackendProvisioner::checkForUpdates()
{
    // 按下标走，不用范围 for：查询是同步应答的（真实现是异步的，假件不是），
    // 应答里会改 m_supplies 的内容，拿着一份引用遍历就是在读一个正在被改的东西。
    for (int index = 0; index < m_supplies.size(); ++index)
        startReleaseQuery(m_supplies.at(index).backend, /*isInstall=*/false);
}

void BackendProvisioner::install(BackendId backend)
{
    startReleaseQuery(backend, /*isInstall=*/true);
    // 装 yt-dlp 顺带把它的合并依赖也装上：卡上那颗按钮修的是「这条路不能用」，
    // 而 ffmpeg 缺失同样让视频档整档不能用（2026-11-04 实机：没 ffmpeg 时 yt-dlp
    // 下完两条流合并不了、仍以 0 退出）。不链这一步，「yt-dlp 装好了但合并不了」
    // 就要等到下一次启动的 installMissing 才补得上。
    if (backend == BackendId::YtDlp)
        ensureFfmpegSupply();
}

void BackendProvisioner::ensureFfmpegSupply()
{
    const int index = supplyIndex(BackendId::Ffmpeg);
    if (index < 0 || m_jobs.at(index).active)
        return;
    const SupplyState state = m_supplies.at(index).state;
    if (state == SupplyState::NotInstalled || state == SupplyState::Failed
        || state == SupplyState::UpdateAvailable)
        startReleaseQuery(BackendId::Ffmpeg, /*isInstall=*/true);
}

void BackendProvisioner::installMissing()
{
    // 按当前快照决定要装哪些：install() 会改状态，边遍历边改就会漏掉或多装。
    const QList<BackendSupply> snapshot = m_supplies;
    for (const BackendSupply &supply : snapshot) {
        if (supply.state == SupplyState::NotInstalled || supply.state == SupplyState::Failed)
            install(supply.backend);
    }
}

void BackendProvisioner::startReleaseQuery(BackendId backend, bool isInstall)
{
    const int index = supplyIndex(backend);
    const ManagedBackend *descriptor = descriptorFor(backend);
    if (index < 0 || !descriptor)
        return;

    Job &job = m_jobs[index];
    // 已经有一次在飞就不再起一次：两张卡上的按钮都能点，重复下载会把同一个文件写两遍。
    if (job.active)
        return;

    // 探测还没出结果：压着，出结果再发。同一后端只压一条（installMissing 与
    // checkForUpdates 撞在探测窗口里时合一），装的那份诉求优先。
    if (!m_probeResolved) {
        for (PendingStart &pending : m_pendingStarts) {
            if (pending.backend == backend) {
                pending.isInstall = pending.isInstall || isInstall;
                return;
            }
        }
        m_pendingStarts.append(PendingStart{backend, isInstall});
        return;
    }

    job = Job{};
    job.active = true;
    job.isInstall = isInstall;
    job.usingMirror = !m_nativePreferred;
    job.releaseUrl = nativeReleaseUrl(*descriptor);

    BackendSupply &supply = m_supplies[index];
    supply.state = SupplyState::Checking;
    supply.detail.clear();
    emit suppliesChanged();

    m_transfer->get(job.releaseUrl);
}

void BackendProvisioner::applyRelease(BackendId backend, const QByteArray &payload)
{
    const int index = supplyIndex(backend);
    if (index < 0)
        return;

    Job &job = m_jobs[index];
    const auto asset = pickReleaseAsset(payload, backend);
    if (!asset) {
        job.active = false;
        BackendSupply &supply = m_supplies[index];
        supply.latestVersion.clear();
        if (job.isInstall) {
            fail(backend,
                 QStringLiteral("上游这一版没有给出本机可用的包。到上游发行页手动下载，"
                                "或稍后再检查一次。"));
            return;
        }
        // 只是查更新：查不到就当没查到，不把好好的后端标成坏的。
        recomputeState(supply);
        emit suppliesChanged();
        return;
    }

    BackendSupply &supply = m_supplies[index];
    supply.latestVersion = asset->version;
    if (!job.isInstall) {
        job.active = false;
        recomputeState(supply);
        emit suppliesChanged();
        return;
    }

    if (!asset->digest.startsWith(QStringLiteral("sha256:")) || asset->digest.size() != 71) {
        fail(backend, QStringLiteral("上游未提供有效的 SHA-256 校验值，已停止安装。"));
        return;
    }
    startAssetDownload(backend, *asset);
}

void BackendProvisioner::startAssetDownload(BackendId backend, const ReleaseAsset &asset)
{
    const int index = supplyIndex(backend);
    if (index < 0)
        return;

    Job &job = m_jobs[index];
    job.asset = asset;
    // 清单与资产名认原生 URL（出处记的是上游，不是链路），请求打当前链路的那一个。
    job.assetUrl = linkUrl(job.usingMirror, asset.downloadUrl);
    // 下载是新的一个阶段：查发行版那一步用掉的重试预算与换链路机会都不带过来。
    job.attempts = 0;
    job.switchCount = 0;

    BackendSupply &supply = m_supplies[index];
    supply.state = SupplyState::Downloading;
    supply.downloadSizeBytes = asset.sizeBytes;
    supply.percent = asset.sizeBytes > 0 ? 0 : -1;
    emit suppliesChanged();

    m_transfer->get(job.assetUrl);
}

void BackendProvisioner::finishInstall(BackendId backend,
                                       const QByteArray &payload,
                                       const ReleaseAsset &asset)
{
    const int index = supplyIndex(backend);
    if (index < 0)
        return;

    BackendSupply &supply = m_supplies[index];
    const QString digest = QStringLiteral("sha256:") + QString::fromLatin1(
        QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex());
    if (payload.isEmpty() || digest != asset.digest) {
        if (m_jobs.at(index).usingMirror) {
            switchDomain(index);
            return;
        }
        fail(backend, QStringLiteral("安装包 SHA-256 校验失败，已停止安装。请稍后重试。"));
        return;
    }
    // 37MB 下到 100% 之后还要解包一会儿，那段时间显示"下载中 100%"像是卡死了。
    supply.state = SupplyState::Installing;
    supply.percent = -1;
    emit suppliesChanged();

    const QString assetName = QFileInfo(asset.downloadUrl.path()).fileName();
    if (!placeExecutable(backend, payload, assetName)) {
        fail(backend,
             QStringLiteral("没能把 %1 装进托管目录。看看磁盘还剩多少空间，然后再试一次。")
                 .arg(backendName(backend)));
        return;
    }

    const QString directory = managedBackendDirectory(m_backendRoot, backend);
    writeInstallManifest(directory,
                         InstallManifest{asset.version, QDateTime::currentDateTime(),
                                         asset.downloadUrl});

    m_jobs[index].active = false;
    supply.installedVersion = asset.version;
    supply.executablePath = managedExecutablePath(backend);
    supply.detail.clear();
    supply.percent = -1;
    supply.state = SupplyState::Ready;
    recomputeState(supply);
    emit suppliesChanged();
}

// 托管副本"应该在"的那个路径。不托管的后端返回空串。
QString BackendProvisioner::managedExecutablePath(BackendId backend) const
{
    const ManagedBackend *descriptor = descriptorFor(backend);
    if (!descriptor)
        return {};
    return QDir(managedBackendDirectory(m_backendRoot, backend))
        .filePath(descriptor->executableName);
}

// 见头文件声明与 ADR-0008。换域名不等待退避：另一边是全新的一个端点，
// 没有理由替这一边的间歇故障再站一会儿。下载阶段换域名从 0% 重下（v0.1 无续传）。
void BackendProvisioner::switchDomain(int index)
{
    Job &job = m_jobs[index];
    ++job.switchCount;
    job.usingMirror = !job.usingMirror;
    job.attempts = 0;
    const QString link = job.usingMirror ? QStringLiteral("镜像") : QStringLiteral("原生");

    job.assetUrl = linkUrl(job.usingMirror, job.asset.downloadUrl);
    BackendSupply &supply = m_supplies[index];
    supply.percent = supply.downloadSizeBytes > 0 ? 0 : -1;
    emit suppliesChanged();
    qWarning() << "供给换链路，重下资产:" << link << job.assetUrl.toString();
    m_transfer->get(job.assetUrl);
}

void BackendProvisioner::fail(BackendId backend, const QString &detail)
{
    const int index = supplyIndex(backend);
    if (index < 0)
        return;

    m_jobs[index].active = false;
    BackendSupply &supply = m_supplies[index];
    supply.state = SupplyState::Failed;
    supply.detail = detail;
    supply.percent = -1;
    // 可用性重新按磁盘判：升级失败不该把一个原本能用的副本说成不在。
    const QString executable = managedExecutablePath(backend);
    supply.executablePath = QFileInfo::exists(executable) ? executable : QString();
    emit suppliesChanged();
}

bool BackendProvisioner::placeExecutable(BackendId backend,
                                         const QByteArray &payload,
                                         const QString &assetName)
{
    const ManagedBackend *descriptor = descriptorFor(backend);
    if (!descriptor)
        return false;

    const QString directory = managedBackendDirectory(m_backendRoot, backend);
    if (!QDir().mkpath(directory)) {
        qWarning() << "托管目录建不出来:" << directory;
        return false;
    }
    const QString target = QDir(directory).filePath(descriptor->executableName);

    if (!assetName.endsWith(QLatin1StringView{".zip"}, Qt::CaseInsensitive)) {
        // 升级时目标文件已经存在，QSaveFile 会直接替换它。
        return writeAtomically(target, payload);
    }

    // 资产是 zip：解到托管目录里，然后把压缩包本身删掉。
    // 解包用系统自带的 bsdtar（Windows 10 1803 起随系统），不引第三方解压库——
    // AGENTS.md 不许新增依赖。
    const QString archive = QDir(directory).filePath(assetName);
    if (!writeAtomically(archive, payload))
        return false;

    const QString tar = findArchiveTool();
    if (tar.isEmpty()) {
        qWarning() << "系统里没有 tar.exe，解不开" << archive;
        QFile::remove(archive);
        return false;
    }

    // 同步等它跑完。这是整个供给流程里唯一一处阻塞：解 37MB 的 zip 在本机是几百毫秒量级，
    // 而为了它把安装流程拆成异步状态机，代价比这一次停顿大。
    QProcess process;
    process.setProgram(tar);
    process.setArguments({QStringLiteral("-xf"),
                          QDir::toNativeSeparators(archive),
                          QStringLiteral("-C"),
                          QDir::toNativeSeparators(directory)});
    process.start();
    const bool finished = process.waitForFinished(120'000);
    if (!finished || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        qWarning() << "解包失败:" << archive << process.errorString()
                   << QString::fromUtf8(process.readAllStandardError());
        QFile::remove(archive);
        return false;
    }

    QFile::remove(archive);
    // wx 的 zip 是平的，解完 executable 就在根上；ffmpeg 上游的 zip 套一层顶层目录
    // （目录名跟着版本走），executable 在顶层目录的 bin\ 里。两种形状都收得下：
    if (!collectNestedExecutable(directory, descriptor->executableName)) {
        qWarning() << "解包完没有找到" << target;
        return false;
    }
    return true;
}

// 见 provisioning.h 的声明。实现认形状不认版本名：以 executable 为锚往下找，
// 不假设顶层目录叫什么——上游改一次目录名不该是一次供给事故。
bool collectNestedExecutable(const QString &directory, const QString &executableName)
{
    const QDir root(directory);
    if (QFileInfo::exists(root.filePath(executableName)))
        return true;

    QString found;
    QDirIterator it(directory, {executableName}, QDir::Files, QDirIterator::Subdirectories);
    if (it.hasNext())
        found = it.next();
    if (found.isEmpty())
        return false;

    // 把 executable 那一目录里的文件整体搬上根：ffprobe 与它同目录，yt-dlp 两个都要认。
    // 升级时根上躺着旧版同名文件，rename 不覆盖，先删再搬。
    const QDir sourceDir = QFileInfo(found).absolutePath();
    const QStringList siblings = sourceDir.entryList(QDir::Files);
    for (const QString &name : siblings) {
        const QString destination = root.filePath(name);
        QFile::remove(destination);
        if (!QFile::rename(sourceDir.filePath(name), destination)) {
            qWarning() << "搬不动托管供给的文件:" << sourceDir.filePath(name) << destination;
            return false;
        }
    }

    // 顶层目录（含搬空了的 bin\ 与 doc\、presets\ 这些我们用不着的）整棵删掉：
    // 升级会解出一个新名字的顶层目录，旧的留着就在托管目录里永远积着。
    const QString relative = root.relativeFilePath(sourceDir.absolutePath());
    const QString top = relative.section(QLatin1Char{'/'}, 0, 0);
    if (top != QLatin1StringView{"."} && !top.startsWith(QLatin1StringView{".."}))
        QDir(root.filePath(top)).removeRecursively();
    return true;
}

// 按"文件在不在 + 已装版本 vs 远端版本"重算状态。调用方负责先把 state 摆回一个非在飞的值：
// 这个函数不知道有没有安装在进行中，它只回答"照现在这三样东西，卡上该显示什么"。
void BackendProvisioner::recomputeState(BackendSupply &supply)
{
    if (supply.executablePath.isEmpty()) {
        supply.state = SupplyState::NotInstalled;
        return;
    }
    // 装是装了、但不知道是哪一版（清单丢了）：那时也算有待办，因为没法证明它是最新的。
    if (supply.installedVersion.isEmpty()) {
        supply.state = supply.latestVersion.isEmpty() ? SupplyState::Ready
                                                      : SupplyState::UpdateAvailable;
        return;
    }
    supply.state = isNewerVersion(supply.latestVersion, supply.installedVersion)
                       ? SupplyState::UpdateAvailable
                       : SupplyState::Ready;
}

int BackendProvisioner::supplyIndex(BackendId backend) const
{
    for (int index = 0; index < m_supplies.size(); ++index) {
        if (m_supplies.at(index).backend == backend)
            return index;
    }
    return -1;
}

int BackendProvisioner::jobIndexForUrl(const QUrl &url) const
{
    for (int index = 0; index < m_jobs.size(); ++index) {
        const Job &job = m_jobs.at(index);
        if (job.active && (url == job.releaseUrl || url == job.assetUrl))
            return index;
    }
    return -1;
}

} // namespace octograb
