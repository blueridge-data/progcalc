#include "calculator.h"
#include "statefile.h"
#include "theme.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>

// The QML module is built into a static library, so its plugin has to be registered by hand.
Q_IMPORT_QML_PLUGIN(ProgcalcPlugin)

namespace
{

QtMessageHandler defaultHandler = nullptr;

// Qt 6.12 asks the desktop portal for its settings before it registers the app with it, so the
// portal turns the registration down and Qt warns on every start, as it does for every Qt app on
// the desktop. Nothing is lost by it: only sandboxed apps need the registration. That one message
// is dropped; the rest go on as Qt would have them.
void FilterMessages(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (type == QtWarningMsg && qstrcmp(context.category, "qt.qpa.services") == 0 &&
        message.startsWith("Failed to register with host portal"))
    {
        return;
    }
    defaultHandler(type, context, message);
}

} // namespace

int main(int argc, char *argv[])
{
    defaultHandler = qInstallMessageHandler(FilterMessages);
    QGuiApplication app(argc, argv);
    app.setApplicationName("progcalc");
    // Lets the compositor and launcher match the window to progcalc.desktop and its icon.
    app.setDesktopFileName("progcalc");
    QQuickStyle::setStyle("Material");

    Calculator calculator;
    // Restores the last run's modes, ans, variables and history before the window shows them, and
    // saves them as they change and on quit.
    StateFile stateFile(calculator);
    Theme theme;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("calculator", &calculator);
    engine.rootContext()->setContextProperty("theme", &theme);
    // A window that fails to load is created as nothing (objectCreationFailed says so from Qt 6.4).
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreated, &app,
        [](QObject *window, const QUrl &) {
            if (window == nullptr)
            {
                QCoreApplication::exit(1);
            }
        },
        Qt::QueuedConnection);
    // Loaded by path: QQmlApplicationEngine::loadFromModule needs Qt 6.5.
    engine.load(QUrl("qrc:/Progcalc/Main.qml"));

    return app.exec();
}
