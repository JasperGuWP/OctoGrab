#include <core/ytdlpoutput.h>

#include <QDate>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

namespace octograb::ytdlp {

namespace {

// 必须与 tests/fixtures/ytdlp/record.py 的 PROGRESS_TEMPLATE 逐字段同序。
// 两边真跑偏了，用录制 fixture 的解析测试会立刻红——那份保证在测试里，不在这行注释里。
const QLatin1StringView kProgressTemplate{
    "download:%(progress.status)s|%(progress.downloaded_bytes)s|%(progress.total_bytes)s"
    "|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.eta)s"
    "|%(info.extractor)s|%(info.id)s"};

enum ProgressField {
    StatusField = 0,
    DownloadedBytesField,
    TotalBytesField,
    TotalBytesEstimateField,
    SpeedField,
    EtaField,
    PlatformField,
    ContentIdField,
    ProgressFieldCount,
};

// yt-dlp 用字面 "NA" 表示「这个值没有」。
bool isNotAvailable(QStringView text)
{
    return text.isEmpty() || text == u"NA";
}

std::optional<qint64> parseInteger(QStringView text)
{
    if (isNotAvailable(text))
        return std::nullopt;
    bool ok = false;
    const qint64 value = text.toLongLong(&ok);
    return ok ? std::optional{value} : std::nullopt;
}

std::optional<double> parseReal(QStringView text)
{
    if (isNotAvailable(text))
        return std::nullopt;
    bool ok = false;
    const double value = text.toDouble(&ok);
    return ok ? std::optional{value} : std::nullopt;
}

// JSON 里缺失、null 与非目标类型一律当作「后端没报」，不填零值。
std::optional<QString> optionalString(const QJsonObject &info, const QString &key)
{
    const QJsonValue value = info.value(key);
    if (!value.isString())
        return std::nullopt;
    const QString text = value.toString();
    return text.isEmpty() ? std::nullopt : std::optional{text};
}

std::optional<qint64> optionalInteger(const QJsonObject &info, const QString &key)
{
    const QJsonValue value = info.value(key);
    if (!value.isDouble())
        return std::nullopt;
    return static_cast<qint64>(value.toDouble());
}

std::optional<MediaEntry> entryFromInfo(const QJsonObject &info, const QUrl &requestUrl)
{
    const auto platform = optionalString(info, QStringLiteral("extractor"));
    const auto contentId = optionalString(info, QStringLiteral("id"));
    const auto title = optionalString(info, QStringLiteral("title"));
    // 认不出是哪条内容的对象不成其为条目：既没法算去重键，也没法命名。
    if (!platform || !contentId || !title)
        return std::nullopt;

    MediaEntry entry;
    entry.platform = *platform;
    entry.contentId = *contentId;
    entry.title = *title;
    entry.author = optionalString(info, QStringLiteral("uploader")).value_or(QString());

    const QUrl webpageUrl{optionalString(info, QStringLiteral("webpage_url")).value_or(QString())};
    entry.sourceUrl = webpageUrl.isValid() ? webpageUrl : requestUrl;

    // vcodec 缺失或为 "none" 即纯音频格式。
    const auto videoCodec = optionalString(info, QStringLiteral("vcodec"));
    entry.mediaType = (!videoCodec || *videoCodec == QLatin1StringView{"none"}) ? MediaType::Audio
                                                                               : MediaType::Video;

    entry.durationSeconds = optionalInteger(info, QStringLiteral("duration"));
    entry.resolutionHeight = [&] {
        const auto height = optionalInteger(info, QStringLiteral("height"));
        return height ? std::optional{static_cast<int>(*height)} : std::nullopt;
    }();

    auto sizeBytes = optionalInteger(info, QStringLiteral("filesize"));
    if (!sizeBytes)
        sizeBytes = optionalInteger(info, QStringLiteral("filesize_approx"));
    entry.sizeBytes = sizeBytes;

    if (const auto uploadDate = optionalString(info, QStringLiteral("upload_date"))) {
        const QDate date = QDate::fromString(*uploadDate, QStringLiteral("yyyyMMdd"));
        if (date.isValid())
            entry.uploadDate = date;
    }

    return entry;
}

QString heightCappedSelector(int maxHeight)
{
    const QString cap = QStringLiteral("[height<=%1]").arg(maxHeight);
    return QStringLiteral("bestvideo%1+bestaudio/best%1").arg(cap);
}

QString formatSelector(const TierSelection &tier)
{
    // 音频档不看画质档：分辨率对纯音频没有意义。哪一档该灰掉是票 06 的事。
    if (tier.mediaType == MediaType::Audio)
        return QStringLiteral("bestaudio/best");

    switch (tier.quality) {
    case QualityTier::Resolution2160:
        return heightCappedSelector(2160);
    case QualityTier::Resolution1080:
        return heightCappedSelector(1080);
    case QualityTier::Resolution720:
        return heightCappedSelector(720);
    case QualityTier::Original:
    case QualityTier::BestAvailable:
        // yt-dlp 自己的默认选择器就是「最高可用」，这两档在它这里同值。
        // 区别只在别的后端上成立：douyin 的「原始」是上游一个独立选项（票 06）。
        break;
    }
    return QStringLiteral("bestvideo*+bestaudio/best");
}

} // namespace

QList<MediaEntry> parseDumpJson(const QByteArray &output, const QUrl &requestUrl)
{
    QList<MediaEntry> entries;
    const QList<QByteArray> lines = output.split('\n');
    for (const QByteArray &line : lines) {
        const QByteArray trimmed = line.trimmed();
        if (trimmed.isEmpty())
            continue;

        QJsonParseError error{};
        const QJsonDocument document = QJsonDocument::fromJson(trimmed, &error);
        if (error.error != QJsonParseError::NoError || !document.isObject())
            continue;

        if (auto entry = entryFromInfo(document.object(), requestUrl))
            entries.append(std::move(*entry));
    }
    return entries;
}

std::optional<DownloadProgress> parseProgressLine(QStringView line)
{
    const QList<QStringView> fields = line.trimmed().split(u'|');
    if (fields.size() != ProgressFieldCount)
        return std::nullopt;
    if (fields[StatusField] != u"downloading")
        return std::nullopt;

    const auto downloadedBytes = parseInteger(fields[DownloadedBytesField]);
    const QString platform = fields[PlatformField].toString();
    const QString contentId = fields[ContentIdField].toString();
    if (!downloadedBytes || platform.isEmpty() || contentId.isEmpty())
        return std::nullopt;

    DownloadProgress progress;
    progress.platform = platform;
    progress.contentId = contentId;
    progress.downloadedBytes = *downloadedBytes;

    // 分片与流式格式的 total_bytes 是 NA，那时才有估算值。
    auto totalBytes = parseInteger(fields[TotalBytesField]);
    if (!totalBytes)
        totalBytes = parseInteger(fields[TotalBytesEstimateField]);
    progress.totalBytes = totalBytes;

    progress.bytesPerSecond = parseReal(fields[SpeedField]);
    if (const auto eta = parseInteger(fields[EtaField]))
        progress.secondsRemaining = static_cast<int>(*eta);

    return progress;
}

QStringList resolveArguments(const QUrl &url)
{
    return {
        // 本票只吃单链接；合集解析成可勾选列表属票 05。
        QStringLiteral("--no-playlist"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--dump-json"),
        url.toString(),
    };
}

QStringList downloadArguments(const TierSelection &tier,
                              const QString &stagingDirectory,
                              const QString &resultFilePath,
                              const QUrl &url)
{
    return {
        QStringLiteral("--no-playlist"),
        QStringLiteral("--no-warnings"),
        // --newline：一行一条进度，不然 QProcess 读到的是被回车覆写的同一行。
        QStringLiteral("--newline"),
        // --print 会把进度整个吞掉，所以走 --print-to-file：进度留在 stdout，
        // 合并后的最终产物路径单独落一个文件。
        QStringLiteral("--no-simulate"),
        QStringLiteral("--progress-template"),
        QString{kProgressTemplate},
        QStringLiteral("--print-to-file"),
        QStringLiteral("after_move:filepath"),
        resultFilePath,
        QStringLiteral("-o"),
        QDir(stagingDirectory).filePath(QStringLiteral("%(id)s.%(ext)s")),
        QStringLiteral("-f"),
        formatSelector(tier),
        url.toString(),
    };
}

} // namespace octograb::ytdlp
