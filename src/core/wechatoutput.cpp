#include <core/wechatoutput.h>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace octograb::wechat {

namespace {

// YAML 单引号标量里只有单引号本身需要转义（写成两个）。用单引号而不是双引号：
// Windows 路径里的反斜杠在双引号标量中是转义符，会把路径吃掉一半（与 douyinoutput 同一个做法）。
QString yamlQuoted(const QString &text)
{
    QString quoted = text;
    quoted.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + quoted + QLatin1Char('\'');
}

// 分隔符。要挑一个上游的文件名清洗不会删掉、而昵称与标题里又几乎不会出现的字符：
// 上游删的是 `<>:"/\|?*` 与控制字符，`~` 不在其中。
const QLatin1Char kFieldSeparator{'~'};

bool isVideoSuffix(const QString &suffix)
{
    return suffix == QLatin1StringView{"mp4"} || suffix == QLatin1StringView{"mov"}
           || suffix == QLatin1StringView{"mkv"} || suffix == QLatin1StringView{"webm"}
           || suffix == QLatin1StringView{"m4v"} || suffix == QLatin1StringView{"flv"}
           || suffix == QLatin1StringView{"avi"};
}

bool isAudioSuffix(const QString &suffix)
{
    return suffix == QLatin1StringView{"mp3"} || suffix == QLatin1StringView{"m4a"}
           || suffix == QLatin1StringView{"aac"} || suffix == QLatin1StringView{"flac"}
           || suffix == QLatin1StringView{"wav"};
}

} // namespace

QString apiBaseUrl()
{
    return QStringLiteral("http://127.0.0.1:%1").arg(kApiPort);
}

QString configYaml(const QString &runtimeDirectory, const QString &stagingDirectory)
{
    // absolutePath() 一律用正斜杠，YAML 与上游的 Go 都吃得下；
    // 直接用外面递进来的字符串就可能带着反斜杠。
    const QString runtime = QDir(runtimeDirectory).absolutePath();
    const QString staging = QDir(stagingDirectory).absolutePath();

    // 只写我们要覆盖的键，其余留给上游自己的默认值（它的 LoadConfig 给每个键都注册了 Default，
    // 实测缺键不会跑偏）。刻意不写的两个：
    // - `channels.download.defaultHighest`：画质由人在微信里选（spec 故事 14），
    //   默认值留给上游，档位统一是票 06 的事。
    // - `update.*`：升级由我们的供给那一半管（ADR-0003），不让上游自己换掉托管副本。
    return QStringLiteral("workdir: %1\n"
                          "\n"
                          "download:\n"
                          "  dir: %2\n"
                          "  filenameTemplate: \"{{created_at}}~{{author}}~{{title}}\"\n"
                          "\n"
                          "api:\n"
                          "  hostname: \"127.0.0.1\"\n"
                          "  port: %3\n"
                          "\n"
                          "db:\n"
                          "  type: \"sqlite\"\n"
                          "  filepath: %4\n"
                          "\n"
                          "proxy:\n"
                          "  enabled: true\n"
                          "  system: false\n"
                          "  tun: false\n"
                          "  hostname: \"127.0.0.1\"\n"
                          "  port: %5\n"
                          "  skipInstallRootCert: true\n"
                          "\n"
                          "channels:\n"
                          "  download:\n"
                          "    cover: false\n"
                          "    frontend: false\n")
        .arg(yamlQuoted(runtime),
             yamlQuoted(staging),
             QString::number(kApiPort),
             yamlQuoted(runtime + QStringLiteral("/data.db")),
             QString::number(kProxyPort));
}

QStringList startArguments(const QString &configFilePath)
{
    return {QStringLiteral("-c"), configFilePath};
}

std::optional<MediaType> mediaTypeForStagedFile(const QString &filePath)
{
    // suffix() 取的是最后一个点之后那一段，所以 "标题.mp4.tmp" 与 "abc.part" 都落在
    // tmp / part 上，不会被当成产物：上游下载中就叫这两个名字，认错了会入库半个文件。
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    if (isVideoSuffix(suffix))
        return MediaType::Video;
    if (isAudioSuffix(suffix))
        return MediaType::Audio;
    return std::nullopt;
}

StagedFileMeta parseStagedFileName(const QString &fileName)
{
    const QString base = QFileInfo(fileName).completeBaseName();
    const QStringList fields = base.split(kFieldSeparator);

    StagedFileMeta meta;
    // 段数不够就不是我们那份模板渲染出来的（用户自己往临时区丢了文件、或上游改了模板）：
    // 退回文件名本身当标题，其余字段留空——入库一条元数据少的，好过整条不入库。
    if (fields.size() < 3) {
        meta.title = base;
        return meta;
    }

    bool parsed = false;
    const qlonglong seconds = fields.at(0).toLongLong(&parsed);
    // 0 是上游的"没给"，不是 1970-01-01：那种日期会在界面上显示成一个看得见的谎。
    if (parsed && seconds > 0) {
        if (const QDateTime moment = QDateTime::fromSecsSinceEpoch(seconds, Qt::UTC); moment.isValid())
            meta.uploadDate = moment.date();
    }

    meta.author = fields.at(1);
    // 标题在最后，所以它自己带分隔符也只是并回去（section 从第 2 段起、按同一个分隔符重新接上）；
    // 作者带分隔符会串到标题上，罕见且无害。
    meta.title = base.section(kFieldSeparator, 2);
    if (meta.title.isEmpty())
        meta.title = base;
    return meta;
}

QString fileDedupeKey(const QString &filePath)
{
    if (filePath.isEmpty())
        return {};

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    // addData(QIODevice*) 是分块读的：视频号的原画动辄几百 MB，整个读进内存只为算个哈希不值。
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex()).left(16);
}

RuntimeStatus parseStatusResponse(const QByteArray &json)
{
    RuntimeStatus status;
    const QJsonObject data = QJsonDocument::fromJson(json).object().value(QStringLiteral("data")).toObject();
    // data 缺失（半截响应、HTML 错误页、上游改了形状）一律当"还没起来"：轮询会继续，
    // 直到超时才报失败——那时报的是"没起来"，而不是"我读不懂它说的话"。
    if (data.isEmpty())
        return status;

    status.apiListening = data.value(QStringLiteral("api")).toObject().value(QStringLiteral("listening")).toBool();
    status.proxyListening = data.value(QStringLiteral("proxy")).toObject().value(QStringLiteral("listening")).toBool();
    status.version = data.value(QStringLiteral("version")).toString();
    return status;
}

CertificateStatus parseCertificateStatusResponse(const QByteArray &json)
{
    CertificateStatus status;
    const QJsonObject data = QJsonDocument::fromJson(json).object().value(QStringLiteral("data")).toObject();
    // 装进了根存储与被信任是两件事（组策略可以禁用一张装着的根证书），两个都为真才算数。
    status.trusted = data.value(QStringLiteral("installed")).toBool() && data.value(QStringLiteral("trusted")).toBool();
    status.name = data.value(QStringLiteral("name")).toString();
    status.pem = data.value(QStringLiteral("pem")).toString();
    return status;
}

QString startupFailureReason(QStringView backendOutput)
{
    // 端口被占用是这里最常见的一种：用户自己也在跑一份上游、或上一次没退干净。
    // 说清是端口，用户才知道该关什么。
    if (backendOutput.contains(u"address already in use")
        || backendOutput.contains(u"Only one usage of each socket address")
        || backendOutput.contains(u"bind:"))
        return QStringLiteral("端口被占用了，可能是另一份 wx_channels_download 在跑。"
                              "关掉它，再点一次「启动代理」。");

    if (backendOutput.contains(u"failed to configure proxy")
        || backendOutput.contains(u"拒绝访问") || backendOutput.contains(u"Access is denied"))
        return QStringLiteral("系统代理没能设置。看看是不是有别的程序在管代理，然后再试一次。");

    if (backendOutput.contains(u"配置文件"))
        return QStringLiteral("给后端的配置没能写好。看看磁盘还剩多少空间，然后再试一次。");

    return QStringLiteral("微信后端没能启动。稍后再点一次「启动代理」。");
}

} // namespace octograb::wechat
