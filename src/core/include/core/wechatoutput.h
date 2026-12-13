#pragma once

#include <optional>

#include <QByteArray>
#include <QDate>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <core/tier.h>

namespace octograb::wechat {

// 微信后端（wx_channels_download）的纯函数那一半：生成的配置内容、命令行、产物文件名解析、
// 上游 API 响应的解释与失败原因翻译都在这里；起进程、发 HTTP 请求与监视临时区在 WeChatAdapter 里。
// 分开是为了能测——本机不装上游、不起代理也测得到（与 douyinoutput.h 同一个做法）。
//
// 上游事实（2026-10-29 按 v260907 的源码核实、并在本机跑真 exe 验证）：
// - 发行版是 `!sunnynet` 构建（build/goreleaser.yaml 里 sunnynet 那份被注释掉），所以
//   `PrepareStartPrivileges` 的自提权条件（proxy.tun 或 sunnynet）永不成立；
//   唯一的提权点在 `interceptor.Start()`：根证书没装且没设 skipInstallRootCert 时，它用
//   ShellExecuteExW("runas") 拉一个管理员副本、**原进程立刻 os.Exit(0)**。那个副本与我们
//   没有父子关系，中完整性级别杀不掉——「一键停止后代理进程退出」在首启那条路上就做不到。
//   所以我们一律 skipInstallRootCert: true，证书由 OctoGrab 自己提权装（见 WeChatAdapter）。
// - 根命令前台阻塞，同时起 API 服务（默认 2022）与代理（默认 2023）；启动失败时它打印错误后
//   **阻塞等回车**、并以 0 退出（cmd/root.go 的 wait_for_start_failure），所以进程存活与退出码
//   都不能当状态用，状态一律问 API。
// - 配置缺键不会跑偏：internal/config/config.go 的 LoadConfig 给每个键都注册了 Default。

// 上游的默认端口。注入进微信客户端的那套前端也按这两个端口找服务，所以不改它们：
// 改了端口就得连注入脚本一起验，v0.1 不值得。端口被占用时按失败处理并给用户一句话。
inline constexpr int kApiPort = 2022;
inline constexpr int kProxyPort = 2023;

// API 的根地址。全项目只有这一处拼它。
QString apiBaseUrl();

// ---- 配置与命令行 ----

// 每次启动生成一份 config.yaml 的内容。只写我们要覆盖的键，其余留给上游自己的默认值。
//
// 三处覆盖是这条纵切的关键，各自都有一个"不这么做会怎样"：
// - `download.dir` 指到我们的临时区：上游默认写进用户的「下载」文件夹，那样产物就散在两处，
//   而库目录是唯一事实来源（GLOSSARY.md）。
// - `download.filenameTemplate` 换成我们自己的：上游默认是 `{{filename}}_{{spec}}`，
//   只有标题与一个编解码标记（spec 是 `xWT111` 这种 FileFormat，不是分辨率）。产物没有 URL 与
//   内容 ID，作者与发布日期只能靠文件名带出来，所以模板是我们的接口的一部分。
// - `proxy.system: false` + `proxy.skipInstallRootCert: true`：代理照起，但系统代理与证书
//   都由我们按顺序来（先确认证书受信、再打开系统代理），避免证书还没装好就把整机流量
//   导进一个不被信任的 MITM。
QString configYaml(const QString &runtimeDirectory, const QString &stagingDirectory);

// 命令行：`-c <配置>`。workdir 走配置里的绝对路径——实测 `--workdir` 给相对值时，上游按
// 配置文件所在目录再拼一次，会多出一层目录。
QStringList startArguments(const QString &configFilePath);

// ---- 临时区里的产物 ----

// 这个文件是不是产物，是的话是什么类型。临时区里还会有上游的中间文件
// （下载中是 `.tmp`，分段是 `.part`）与封面图，认错了就会把一张图当视频入库。
std::optional<MediaType> mediaTypeForStagedFile(const QString &filePath);

// 我们的模板渲染出来的文件名 → 元数据。模板是
// `{{created_at}}~{{author}}~{{title}}`：定长字段在前、自由文本在后，于是标题里带 `~`
// 也只是并回标题（作者里带 `~` 会串到标题上，罕见且无害）。
//
// 上游会把渲染结果按 235 字节截断、并**删掉**（不是替换）`<>:"/\|?*` 与控制字符，
// 所以截断只会吃掉末尾的标题，前两段字段仍然对得上。
struct StagedFileMeta {
    QString author;
    QString title;
    // created_at 是 Unix 秒。0 与解析不出来一律当没有——存一个 1970-01-01 进 sidecar
    // 等于在界面上撒一个看得见的谎。
    std::optional<QDate> uploadDate;
};

// 认不出模板（用户自己往临时区丢了文件、或上游改了模板）就退回文件名本身当标题，
// 作者与日期留空：入库一条元数据少的，好过整条不入库。
StagedFileMeta parseStagedFileName(const QString &fileName);

// 去重键：文件内容的 SHA-256 前 16 位十六进制。
//
// 微信产物没有 URL 与内容 ID，spec 把去重键定为退化成文件哈希。上游的资源 id 本来更好
// （它是平台侧的身份），但视频号的对象 id 形如 `export/UzFf...`，含 `/`，而上游的文件名
// 清洗会把它删掉——经文件名带回来的 id 是有损的，拿它当键会让两条不同的内容撞上。
// 16 位（64 bit）对一个个人素材库足够，且它要进库文件名：全量 64 位会把主名的预算吃掉一半。
// 读不到文件返回空串，那时调用方不入库。
QString fileDedupeKey(const QString &filePath);

// ---- 上游 API 的响应 ----

// `GET /api/status`。判活认它，不认进程：首启那条路上进程可能是别人的（见文件头）。
struct RuntimeStatus {
    bool apiListening = false;
    bool proxyListening = false;
    QString version;
};
// 认不出（不是 JSON、或没有 data）就返回全 false 的空结构：那时按"还没起来"处理，
// 轮询会继续，直到超时才报失败。
RuntimeStatus parseStatusResponse(const QByteArray &json);

// `GET /api/proxy/certificate/status`。pem 就是要装进根存储的那张证书，响应里直接带着，
// 不必再问 `/api/proxy/certificate/pem`。
struct CertificateStatus {
    // installed 与 trusted 都为真才算数：装进了根存储但不被信任（比如被组策略禁用）时，
    // 微信那边的握手照样失败，而那种情况下再装一遍也没有用，要给用户另一句话。
    bool trusted = false;
    QString name;
    QString pem;
};
CertificateStatus parseCertificateStatusResponse(const QByteArray &json);

// ---- 失败原因翻译 ----

// 启动失败时上游打印的那段话 → 一句用户能看懂的（ui.md：两句封顶，不贴后端原文）。
// 特征串摘自 2026-10-29 读到的上游源码与本机实测输出，不是完整枚举；
// 认不出来就给一句通用的，并把"再试一次"作为可做的动作。
QString startupFailureReason(QStringView backendOutput);

} // namespace octograb::wechat
