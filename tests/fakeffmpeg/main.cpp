#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QThread>

// 测试专用假 ffmpeg/ffprobe（票 22）：同一个可执行被拷成 ffmpeg.exe 与 ffprobe.exe
// 两个名字，靠名字认角色。行为由环境变量指挥，于是真队列的串行/超时/失败/进度
// 那半边能在自动化里跑，不依赖本机装没装托管 ffmpeg。
//
//   OCTOGRAB_FAKEPROBE_JSON   ffprobe 输出的 JSON（缺省空 streams）
//   OCTOGRAB_FAKEPROBE_FAIL   置了则 ffprobe 退出码 1
//   OCTOGRAB_FAKEFFMPEG_MODE  copy（缺省）/ fail / hang / gate
//   OCTOGRAB_FAKEFFMPEG_LOG   每次 ffmpeg 启动把参数追加一行进去（验串行与命令形状）
//   OCTOGRAB_FAKEFFMPEG_GATE  gate 模式等这个文件出现才继续（最多 5 秒）
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const bool isProbe = QFileInfo(app.applicationFilePath()).fileName().compare(
                             QStringLiteral("ffprobe.exe"), Qt::CaseInsensitive) == 0;
    if (isProbe) {
        if (qEnvironmentVariableIsSet("OCTOGRAB_FAKEPROBE_FAIL"))
            return 1;
        const QByteArray json = qgetenv("OCTOGRAB_FAKEPROBE_JSON");
        QTextStream out(stdout);
        out << (json.isEmpty() ? QByteArray("{\"streams\":[],\"format\":{}}") : json);
        return 0;
    }

    const QString log = qEnvironmentVariable("OCTOGRAB_FAKEFFMPEG_LOG");
    if (!log.isEmpty()) {
        QFile file(log);
        if (file.open(QIODevice::Append | QIODevice::Text)) {
            QTextStream stream(&file);
            stream << args.mid(1).join(QLatin1Char(' ')) << '\n';
        }
    }

    QString input;
    const int i = args.indexOf(QStringLiteral("-i"));
    if (i >= 0 && i + 1 < args.size())
        input = args.at(i + 1);
    const QString output = args.last();
    const QString mode = qEnvironmentVariable("OCTOGRAB_FAKEFFMPEG_MODE");

    if (mode == QLatin1String("hang")) {
        while (true)
            QThread::msleep(50);
    }
    if (mode == QLatin1String("gate")) {
        const QString gate = qEnvironmentVariable("OCTOGRAB_FAKEFFMPEG_GATE");
        for (int t = 0; t < 200 && !QFileInfo::exists(gate); ++t)
            QThread::msleep(25);
    }
    if (mode == QLatin1String("fail")) {
        QFile file(output);
        file.open(QIODevice::WriteOnly);
        file.write("half");
        return 1;
    }

    // copy：报两块进度（5s / 10s）再把原文件拷成转换产物。
    QTextStream out(stdout);
    out << "out_time_us=5000000\nprogress=continue\n";
    out.flush();
    out << "out_time_us=10000000\nprogress=end\n";
    out.flush();
    QFile::remove(output);
    return QFile::copy(input, output) ? 0 : 1;
}