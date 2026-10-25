#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OctoGrab"));
    app.setOrganizationName(QStringLiteral("OctoGrab"));

    // 控件基线钉死 Basic，不跟平台默认走（ADR-0007）：外观一律由 OctoGrab.UI 自己出，
    // 主题入口只能有一个。必须在 QQmlApplicationEngine 之前设。
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule("OctoGrab", "Main");

    return app.exec();
}
