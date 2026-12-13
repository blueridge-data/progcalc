#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>

// The QML module is built into a static library, so its plugin has to be registered by hand.
Q_IMPORT_QML_PLUGIN(ProgcalcPlugin)
#include <QtTest>

class AppTests : public QObject
{
    Q_OBJECT

  private slots:
    // Fails on any QML warning, so a type or property missing from Qt 6.4 shows up here.
    void MainWindowLoadsCleanly()
    {
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        connect(&engine, &QQmlApplicationEngine::warnings, this,
                [&warnings](const QList<QQmlError> &list) { warnings += list; });

        engine.load(QUrl("qrc:/Progcalc/Main.qml"));

        QCOMPARE(engine.rootObjects().size(), 1);
        for (const QQmlError &warning : warnings)
        {
            qWarning().noquote() << warning.toString();
        }
        QVERIFY(warnings.isEmpty());
    }
};

QTEST_MAIN(AppTests)
#include "app_tests.moc"
