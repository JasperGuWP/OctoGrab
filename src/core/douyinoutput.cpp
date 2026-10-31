#include <core/douyinoutput.h>

#include <QDebug>
#include <QDir>

namespace octograb::douyin {

namespace {

// YAML 单引号标量里只有单引号本身需要转义（写成两个）。用单引号而不是双引号：
// Windows 路径里的反斜杠在双引号标量中是转义符，会把路径吃掉一半。
QString yamlQuoted(const QString &text)
{
    QString quoted = text;
    quoted.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + quoted + QLatin1Char('\'');
}

} // namespace

QString configYaml(const QString &url, const QString &runDirectory, const QString &videoQuality)
{
    // absolutePath() 一律用正斜杠，YAML 与上游的 Python 都吃得下；
    // 直接用外面递进来的字符串就可能带着反斜杠。
    const QString path = QDir(runDirectory).absolutePath();

    return QStringLiteral("link:\n"
                          "  - %1\n"
                          "path: %2\n"
                          "video: true\n"
                          "video_quality: %3\n"
                          "music: false\n"
                          "cover: false\n"
                          "avatar: false\n"
                          "json: false\n")
        .arg(yamlQuoted(url), yamlQuoted(path), yamlQuoted(videoQuality));
}

QString videoQualityFor(QualityTier quality)
{
    switch (quality) {
    case QualityTier::Original:
        // 上游的 original 是"探测上传原片，比最高转码档大就下原片"，代价是每条作品多一次
        // 探测请求。这正是 OctoGrab「原始」档的语义，所以照它自己的名字递过去。
        return QStringLiteral("original");
    case QualityTier::BestAvailable:
        return QStringLiteral("highest");
    case QualityTier::Resolution1080:
        return QStringLiteral("1080p");
    case QualityTier::Resolution720:
        return QStringLiteral("720p");
    case QualityTier::Resolution2160:
        // 走不到这里：这一档在这个后端上不可用（qualitySupport），界面上是灰的，
        // 会话层也拒绝灰掉的下标。真被递进来说明有人绕过了这两道，那是一次契约违约，
        // 留一条日志让它看得见；值照上游对未知值的读法办（按 highest），不编一个
        // 上游不认的 "2160p" 留在配置文件里装作精确。
        qWarning() << "douyin 适配器收到了它不支持的 4K 档，按 highest 处理";
        return QStringLiteral("highest");
    }
    return QStringLiteral("highest");
}

TierSupport mediaTypeSupport(MediaType mediaType)
{
    // spec 的 Out of Scope 写着「douyin 与微信后端的音频档位：能力不对等，UI 灰掉而非实现」。
    // 上游有 music 模式（下作品的音频），但那是"顺带把背景音乐也下下来"，不是"只要音频不要画面"，
    // 拿它兑 OctoGrab 的音频档会下到一个用户没要的额外文件。
    if (mediaType == MediaType::Audio)
        return TierSupport::unsupported(QStringLiteral("抖音后端只下视频作品"));
    return {};
}

TierSupport qualitySupport(QualityTier quality)
{
    // 上游的质量阶梯是 1440p / 1080p / 720p / 540p / 480p / 360p，没有 2160p 这一档，
    // 而它把认不出的值按 highest 处理：递一个 "2160p" 过去等于悄悄给用户下了「最高可用」。
    if (quality == QualityTier::Resolution2160)
        return TierSupport::unsupported(QStringLiteral("抖音最高到 1440p"));
    return {};
}

QStringList downloadArguments(const QString &douyinDirectory, const QString &configPath)
{
    return {
        QDir(douyinDirectory).filePath(QStringLiteral("run.py")),
        QStringLiteral("-c"),
        configPath,
    };
}

QString failureReason(QStringView backendOutput)
{
    // 登录态过期要指向修复入口（spec 故事 32）。入口是设置页 douyin-downloader 状态卡上的
    // 「登录 / 刷新 cookie」：它拉起的正是上游自己的 cookie 获取工具，所以这条指引是真的能走通的，
    // 不像"刷一下 cookie 再试"那样把活儿丢回给用户自己想。
    if (backendOutput.contains(u"LoginRequiredError") || backendOutput.contains(u"2483"))
        return QStringLiteral("douyin-downloader 的登录态过期了。"
                              "到设置页它的状态卡上点「登录 / 刷新 cookie」，再重试。");

    // 上游 README 自述：抖音风控当前挡住 CLI 的单视频下载，刷 cookie 与重试都无效。
    // 这句话是真的会经常出现的，所以要把「换通用后端」这条出路写在原因里。
    if (backendOutput.contains(u"ArgusSecurityPlugin")
        || backendOutput.contains(u"抖音未返回作品详情") || backendOutput.contains(u"风控"))
        return QStringLiteral("抖音的风控挡住了这次下载。稍后再试，或改用 yt-dlp（产物会带水印）。");

    return QStringLiteral("douyin-downloader 没能下完这条内容。检查它的目录与依赖是否装齐。");
}

} // namespace octograb::douyin
