#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

// PROTOTYPE — 抛弃型探针的入口，别合进 main。
//
// 跑法：
//   motion_probe <shotsDir>              活窗口，手点着挑按压档
//   motion_probe <shotsDir> --capture    出静帧 PNG 后自动退出
int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // 与 src/app/main.cpp 同一基线（ADR-0007）：控件外观一律由 OctoGrab.UI 自己出。
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QString shotsDir = QStringLiteral("probe-shots");
    bool capture = false;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--capture"))
            capture = true;
        else
            shotsDir = arg;
    }

    // grabToImage 的 saveToFile 不会替你建目录。
    QDir().mkpath(shotsDir);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    // 必须在 loadFromModule 之前：加载完再 setProperty 就已经错过 Component.onCompleted 了。
    engine.rootContext()->setContextProperty(QStringLiteral("probeShotsDir"), shotsDir);
    engine.rootContext()->setContextProperty(QStringLiteral("probeCapture"), capture);

    engine.loadFromModule("MotionProbe", "MotionProbe");

    return app.exec();
}
