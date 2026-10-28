#include <core/douyinoutput.h>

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

QString configYaml(const QString &url, const QString &runDirectory)
{
    // absolutePath() 一律用正斜杠，YAML 与上游的 Python 都吃得下；
    // 直接用外面递进来的字符串就可能带着反斜杠。
    const QString path = QDir(runDirectory).absolutePath();

    return QStringLiteral("link:\n"
                          "  - %1\n"
                          "path: %2\n"
                          "video: true\n"
                          "music: false\n"
                          "cover: false\n"
                          "avatar: false\n"
                          "json: false\n")
        .arg(yamlQuoted(url), yamlQuoted(path));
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
