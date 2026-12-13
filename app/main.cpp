#include "calculator.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>

// The QML module is built into a static library, so its plugin has to be registered by hand.
Q_IMPORT_QML_PLUGIN(ProgcalcPlugin)

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("progcalc");
    // Lets the compositor and launcher match the window to progcalc.desktop and its icon.
    app.setDesktopFileName("progcalc");
    QQuickStyle::setStyle("Material");

    Calculator calculator;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("calculator", &calculator);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    // Loaded by path: QQmlApplicationEngine::loadFromModule needs Qt 6.5.
    engine.load(QUrl("qrc:/Progcalc/Main.qml"));

    return app.exec();
}
