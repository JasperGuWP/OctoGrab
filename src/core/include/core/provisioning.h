#pragma once

#include <optional>

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <core/backendid.h>

namespace octograb {

// 后端供给（ADR-0003 的自动那一半）：yt-dlp 与 wx_channels_download 都是上游发行的
// Windows 可执行文件，由 OctoGrab 拉取、装进托管目录、并按上游的新发行版升级。
// ffmpeg 也走这套机制，但它不是下载后端：它是 yt-dlp 合并多流视频的依赖，
// 界面上挂在 yt-dlp 那张卡上说（backendid.h 里它不进出处）。
// douyin-downloader 不在这里——它由用户自备（ADR-0003），环境检测在 douyinenvironment.h。

// ---- 发行版解析：纯函数，用录制的真实 GitHub 响应测，测试不联网 ----

// 上游一个发行资产。version 是上游自己的版本号原文，两种命名都不是 semver：
// yt-dlp 用日期 "2026.10.26"，wx_channels_download 用 "v260907"。我们不解释它们的语义，
// 只原样存进安装清单、原样显示在状态卡上——翻译成"我们的"版本号等于撒谎。
struct ReleaseAsset {
    QString version;
    QUrl downloadUrl;
    qint64 sizeBytes = 0;
};

// 从 GitHub `releases/latest` 的响应里挑出本机要装的那个资产。
//
// 挑不到就返回 std::nullopt，不退回一个别的平台或别的架构的包：装错架构的二进制
// 在界面上表现为"下载完了但跑不起来"，比"上游没给出可用的包"难查得多。
// 也跳过 draft 与 prerelease——那是上游还没宣布的版本，自动升级不该抢在用户前面。
std::optional<ReleaseAsset> pickReleaseAsset(const QByteArray &releaseJson, BackendId backend);

// 版本比较：按数字段逐段比（"2026.10.26" > "2026.10.9"，字典序会答反）。
// 段数不同时缺的段当 0；带前缀 v 的先去掉；出现非数字段就整段按 0 算——
// 上游改版本号格式时这里会退化成"不比"，那时状态卡停在已装版本上，不会误报有更新。
bool isNewerVersion(const QString &candidate, const QString &current);

// ---- 安装清单 ----

// 托管副本旁边那个 JSON。记的是"我们装了什么"，不是"上游现在有什么"：
// wx 后端不能靠跑一遍问版本（它一跑就起代理、还要管理员权限装证书），
// 所以它的版本只有这一个来源。yt-dlp 的发行标签与 `--version` 输出同值，也不必再问一次。
struct InstallManifest {
    QString version;
    QDateTime installedAt;
    QUrl sourceUrl;
};

// 读不懂或不存在一律返回 std::nullopt：那时状态卡说"装着但不知道是哪一版"，
// 而不是猜一个版本——猜出来的版本会让升级检查永远答"已是最新"。
std::optional<InstallManifest> readInstallManifest(const QString &backendDirectory);
bool writeInstallManifest(const QString &backendDirectory, const InstallManifest &manifest);

// ---- 落点 ----

// 托管后端的根目录，默认 `%LOCALAPPDATA%\OctoGrab\backends`。
//
// 这是全项目唯一一处推导托管落点的地方，两个后端共用：日后要落"统一后端根目录"
// 那个决定（设置项 runtime/rootDirectory），改这一个函数就够，不用满仓库找字面量。
// 库目录不在这里、也不该搬进来——清空后端根目录的风险面不该包含用户的下载物。
QString defaultBackendRoot();

// `<root>\<后端名>`。后端名照 backendName() 原样用：它已经是 sidecar 里出处的持久化形式，
// 磁盘上再同名就省掉一张映射表。
QString managedBackendDirectory(const QString &backendRoot, BackendId backend);

// zip 解包后的归置：executable 还在顶层目录里时（Gyan ffmpeg 的 zip 是
// 顶层目录\bin\ffmpeg.exe，wx 的 zip 是平的），把它所在目录的文件整体搬上托管根、
// 再删掉顶层目录（升级会解出新名字的顶层目录，旧的不清就永远积着）。
// 已经在根上时什么都不做返回 true；整棵树里都找不到返回 false。
// 单独成函数是为了不靠 115MB 的真 zip 也能测这个形状处理。
bool collectNestedExecutable(const QString &directory, const QString &executableName);

// ---- 下载接缝 ----

// 传输的错误词汇：NetworkTransfer 把非 2xx 报成 "HTTP <status>"，其余是 QNetworkReply
// 的传输层错误串（连接被拒绝、远端关闭连接……）。哪些失败值得重试由这个函数定：
// 5xx、408、429 与一切传输层错误是间歇的，值得再试；其余 4xx 是上游的明确拒绝
// （发行版撤了、限流之外的拒绝），重试只让用户白等几秒。
bool isTransientTransferError(const QString &transferError);

// 镜像拼法（ADR-0008）：前缀 + 完整原生 URL。api.github.com 与发行版资产一个规则，
// 代理返回的 JSON 不改写 browser_download_url，所以资产走镜像时由我们拼。
// 公益代理域名会轮换，失效时改 mirrorUrl 里的常量（连带修订 ADR-0008）。
QUrl mirrorUrl(const QUrl &nativeUrl);

// 一次失败之后该不该换到另一条链路（ADR-0008 的切换规则，switchCount 是本阶段
// 已经换过几次）：只有原生的永久错误是永久的——原生答永久就终局；镜像答永久永远
// 回原生终审；瞬时烧完预算则换去还没试过的那边。每阶段至多换两次、第二次必落在
// 原生上，不会在两条链路间打乒乓。
bool shouldSwitchDomain(bool onNative, bool transientError, int switchCount);

// 真实实现走 QNetworkAccessManager（networktransfer.h），测试里换成按脚本给字节的假件。
class HttpTransfer : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    // 取 url 的整个响应体。不做流式落盘：最大的资产是 ffmpeg 的 zip（约 115MB），落盘就要
    // 处理半个文件、续传与磁盘满，v0.1 不值得；代价是下载期间峰值内存多这么大一块。
    virtual void get(const QUrl &url) = 0;

signals:
    // error 为空即成功。回带 url，让调用方能丢掉已经被更新一次请求取代的结果。
    void finished(const QUrl &url, const QByteArray &payload, const QString &error);
    void progressed(const QUrl &url, qint64 receivedBytes, qint64 totalBytes);
};

// ---- 链路探测接缝（ADR-0008）----

// 「原生 GitHub 链路通不通」的一次性判定。真实实现（linkprobe.h）对 youtube.com:443
// 做一次 TCP connect、2 秒超时；测试注入假件，不真连网。探测结果只定供给先试哪个
// 域名，不承担正确性——运行时两边互为 fallback。
class LinkProbe : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    // BackendProvisioner 构造时调用一次。
    virtual void start() = 0;

signals:
    // 恰好发一次。true → 原生优先；false（连不上、超时、探测自身出错）→ 镜像优先。
    void finished(bool nativeReachable);
};

// ---- 供给状态 ----

// 一个托管后端的供给进度。状态卡直接消费它，所以取值就是界面上要区分的几种情形，
// 不多也不少：Installing（解包/落盘）与 Downloading 分开，是因为 37MB 下到 100% 之后
// 还要解包一会儿，那段时间显示"下载中 100%"像是卡死了。
enum class SupplyState {
    NotInstalled,
    Checking,
    Downloading,
    Installing,
    Ready,
    UpdateAvailable,
    Failed,
};

struct BackendSupply {
    BackendId backend = BackendId::YtDlp;
    SupplyState state = SupplyState::NotInstalled;
    // 已装的那一版；不知道就空（界面按"缺字段整段省略"处理，不显示"未知"）。
    QString installedVersion;
    // 远端最新那一版；没查过或查不到就空。
    QString latestVersion;
    // 托管副本的可执行文件。文件不在就空——可用性认文件，不认清单说了什么。
    QString executablePath;
    qint64 downloadSizeBytes = 0;
    // 失败原因，翻译过的两句话（ui.md：`<出了什么>。<你可以怎么办>`，禁贴后端原文）。
    QString detail;
    // 下载进度百分比；-1 是不知道（上游没给 Content-Length）。
    int percent = -1;
};

// 供给的执行者。它只管托管表里那几个供给（yt-dlp、ffmpeg、wx_channels_download），
// 也不知道路由与媒体库：
// "哪个后端现在能用"由 AppSession 把这里的结论与用户覆盖的路径合起来判。
class BackendProvisioner : public QObject
{
    Q_OBJECT
public:
    // retryBackoffMs 是瞬时传输失败后重试的间隔；默认值对着真网里的间歇窗口取值，
    // 测试注小值，免得退避把套件拖慢。probe 为空 = 没有探测这回事，原生优先、
    // 请求不等待（老行为）；给了探测就先探再发（ADR-0008）。
    BackendProvisioner(QString backendRoot, HttpTransfer *transfer, LinkProbe *probe = nullptr,
                       QObject *parent = nullptr, int retryBackoffMs = 2000);

    const QString &backendRoot() const;

    // 托管的两个后端，顺序固定（状态卡的排列不该随哈希顺序抖）。
    QList<BackendSupply> supplies() const;
    BackendSupply supply(BackendId backend) const;
    // 托管副本在不在。AppSession 用它参与可执行文件的取值顺序。
    QString managedExecutable(BackendId backend) const;

    // 只读磁盘：装了哪一版、文件还在不在。不发网络请求，所以构造完就能叫。
    void rescan();
    // 查远端最新版，不下载。查完 UpdateAvailable 与 Ready 才分得开。
    void checkForUpdates();
    // 下载并装上（已装过时就是升级）。
    void install(BackendId backend);
    // 首次运行：还没有托管副本的都装上。已经有副本的一个都不动——
    // "自动补齐缺失"与"每次启动都重下一遍"是两件事。
    void installMissing();

signals:
    void suppliesChanged();

private:
    // 一个后端的安装进度。两个后端可以同时装，所以是按后端一份，不是一个全局状态机。
    struct Job {
        bool active = false;
        // 查发行版信息与装（下载资产）是两条路：前者查完只更新 latestVersion，
        // 查不到也不算坏；后者查不到就是失败，得给用户一句话。
        bool isInstall = false;
        // 本阶段已重试几次（查发行版与下载资产各有一份预算：进入下载时清零）。
        int attempts = 0;
        // 本阶段当前走哪条链路（ADR-0008）：起始值由探测结果定，失败后可能切到另一边。
        bool usingMirror = false;
        // 本阶段已换过几次链路。瞬时烧完只换一次；镜像的永久错误总能回原生终审，
        // 所以至多两次（见 shouldSwitchDomain）。
        int switchCount = 0;
        QUrl releaseUrl;
        QUrl assetUrl;
        ReleaseAsset asset;
    };

    void startReleaseQuery(BackendId backend, bool isInstall);
    void applyRelease(BackendId backend, const QByteArray &releaseJson);
    // 换到另一条链路重发本阶段失败的请求（ADR-0008）：重试预算清零重来，
    // failedUrl 指明败在查发行版还是下载资产那一步。
    void switchDomain(int index, const QUrl &failedUrl);
    // 装 yt-dlp 时链一步：合并依赖 ffmpeg 缺着或有过期版本就一起装/升。
    void ensureFfmpegSupply();
    void startAssetDownload(BackendId backend, const ReleaseAsset &asset);
    void finishInstall(BackendId backend, const QByteArray &payload, const ReleaseAsset &asset);
    void fail(BackendId backend, const QString &detail);
    // 把下载到的字节变成托管目录里那个可执行文件。资产是 zip 时先落盘再解包（wx 后端），
    // 是单文件时直接落位（yt-dlp）。
    bool placeExecutable(BackendId backend, const QByteArray &payload, const QString &assetName);
    // 托管副本"应该在"的那个路径；不托管的后端返回空串。
    QString managedExecutablePath(BackendId backend) const;
    // 按"文件在不在 + 已装版本 vs 远端版本"重算状态。在飞的安装不被它打断。
    void recomputeState(BackendSupply &supply);
    int supplyIndex(BackendId backend) const;
    int jobIndexForUrl(const QUrl &url) const;

    QString m_backendRoot;
    HttpTransfer *m_transfer;
    LinkProbe *m_probe;
    // 探测的结论：供给先试哪个域名。没有探测时恒为原生。
    bool m_nativePreferred = true;
    // 探测出结果前压着的启动请求（ADR-0008 的赛跑门控），出结果那一刻按序补发。
    bool m_probeResolved = true;
    struct PendingStart {
        BackendId backend;
        bool isInstall;
    };
    QList<PendingStart> m_pendingStarts;
    int m_retryBackoffMs;
    QList<BackendSupply> m_supplies;
    QList<Job> m_jobs;
};

} // namespace octograb

Q_DECLARE_METATYPE(octograb::BackendSupply)
