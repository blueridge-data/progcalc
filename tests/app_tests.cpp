#include "calculator.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>

// The QML module is built into a static library, so its plugin has to be registered by hand.
Q_IMPORT_QML_PLUGIN(ProgcalcPlugin)

class AppTests : public QObject
{
    Q_OBJECT

  private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle("Material");
    }

    // Fails on any QML warning, so a type or property missing from Qt 6.4 shows up here.
    void MainWindowLoadsCleanly()
    {
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        QList<QQmlError> warnings;
        connect(&engine, &QQmlApplicationEngine::warnings, this,
                [&warnings](const QList<QQmlError> &list) { warnings += list; });

        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);

        // Bindings re-run when the value changes, which is where a bad binding warns.
        calculator.SetInput("-1");
        calculator.SetSigned(true);
        calculator.SetInput("1 +");
        calculator.ToggleReal();
        calculator.SetInput("1/3");

        for (const QQmlError &warning : warnings)
        {
            qWarning().noquote() << warning.toString();
        }
        QVERIFY(warnings.isEmpty());
    }

    // Saves screenshots of the window in a few states, to look at by eye. Skipped unless
    // PROGCALC_SCREENSHOTS names a directory.
    void Screenshots()
    {
        const QString directory = qEnvironmentVariable("PROGCALC_SCREENSHOTS");
        if (directory.isEmpty())
        {
            QSKIP("Set PROGCALC_SCREENSHOTS to a directory to save screenshots");
        }

        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        const auto save = [&](const QString &name) {
            QTest::qWait(50);
            QVERIFY(window->grabWindow().save(directory + "/" + name + ".png"));
        };

        calculator.SetInput("field(0xDEADBEEF, 15, 8) << 4");
        save("result");

        calculator.SetBits(8);
        calculator.SetSigned(true);
        calculator.SetInput("x = 0x7F + 1");
        save("signed-overflow");

        calculator.SetInput("x = 0x7F +");
        save("error");

        calculator.SetBits(64);
        calculator.SetSigned(false);
        calculator.SetInput("-1");
        save("64-bit");

        calculator.ToggleReal();
        calculator.SetInput("(1/255)*45");
        save("real");
    }

    void ResultUpdatesAsYouType()
    {
        Calculator calculator;
        calculator.SetInput("0xFF00 >> 8");
        QCOMPARE(calculator.Result(), QString("255"));
        QCOMPARE(calculator.Hex(), QString("0x0000_00FF"));
        QCOMPARE(calculator.Bin(), QString("1111 1111"));
        QVERIFY(calculator.Message().isEmpty());
    }

    void InvalidEntryKeepsTheLastValidResult()
    {
        Calculator calculator;
        calculator.SetInput("12");
        calculator.SetInput("12 +");
        QCOMPARE(calculator.Message(), QString("Incomplete expression"));
        QCOMPARE(calculator.Dec(), QString("12"));
    }

    void CommitSetsAnsAndVariables()
    {
        Calculator calculator;
        calculator.SetInput("mask = 0xF0");
        QCOMPARE(calculator.AssignedName(), QString("mask"));
        calculator.Commit();
        QVERIFY(calculator.Input().isEmpty());
        QCOMPARE(calculator.Result(), QString("240"));

        calculator.SetInput("mask | ans >> 4");
        QCOMPARE(calculator.Result(), QString("255"));
    }

    void CommitIgnoresAnInvalidEntry()
    {
        Calculator calculator;
        calculator.SetInput("1 +");
        calculator.Commit();
        QCOMPARE(calculator.Input(), QString("1 +"));
        QVERIFY(!calculator.HasCommitted());
    }

    void ClearOnAnEmptyEntryResetsAns()
    {
        Calculator calculator;
        calculator.SetInput("7");
        calculator.Commit();
        calculator.Clear();
        QCOMPARE(calculator.Result(), QString("0"));
    }

    void SignedModeShowsTheUnsignedReading()
    {
        Calculator calculator;
        calculator.SetBits(8);
        calculator.SetSigned(true);
        calculator.SetInput("0x80");
        QCOMPARE(calculator.Dec(), QString("-128"));
        QCOMPARE(calculator.DecNote(), QString("unsigned 128"));
        QCOMPARE(calculator.Result(), QString("-128"));
    }

    void SwitchingBaseRewritesTheTypedNumbers()
    {
        Calculator calculator;
        calculator.SetInput("255 + 0x10");
        calculator.SetRadix(16);
        QCOMPARE(calculator.Input(), QString("FF + 10"));
        QCOMPARE(calculator.Result(), QString("0x10F"));

        calculator.SetRadix(2);
        QCOMPARE(calculator.Input(), QString("11111111 + 10000"));

        // An entry that can't be read stays as it is.
        calculator.SetInput("1 $ 2");
        calculator.SetRadix(10);
        QCOMPARE(calculator.Input(), QString("1 $ 2"));
    }

    void RealModeEvaluatesInDoubles()
    {
        Calculator calculator;
        calculator.ToggleReal();
        QVERIFY(calculator.Real());
        QCOMPARE(calculator.Bits(), 64);

        calculator.SetInput("(1/255)*45");
        QCOMPARE(calculator.Result(), QString("0.1764705882352941"));
        QCOMPARE(calculator.F64(), QString("0.1764705882352941"));
        QCOMPARE(calculator.F64Fields(), QString("sign 0  exp -3  mant 0x6969696969696"));
        QCOMPARE(calculator.Hex(), QString("0x3FC6_9696_9696_9696"));

        // Word size is fixed while real mode is on, and comes back after.
        calculator.CycleBits();
        QCOMPARE(calculator.Bits(), 64);
        calculator.ToggleReal();
        QCOMPARE(calculator.Bits(), 32);
        QVERIFY(calculator.F64().isEmpty());
    }

    void AnsConvertsBetweenModes()
    {
        Calculator calculator;
        calculator.SetBits(8);
        calculator.SetSigned(true);
        calculator.SetInput("0xFF");
        calculator.Commit();

        // Signed 8-bit 0xFF is -1, which real mode reads as -1.0. Values for the double come from
        // the Emacs progcalc.
        calculator.ToggleReal();
        QCOMPARE(calculator.Result(), QString("-1.0"));
        QCOMPARE(calculator.AnsEntryForm(), QString("-1.0"));

        calculator.SetInput("ans * 1e20 / 1e20 * 1.0e20");
        QCOMPARE(calculator.Message(), QString("'E' is not a DEC digit"));
        calculator.SetInput("-1.0e20");
        calculator.Commit();
        QCOMPARE(calculator.AnsEntryForm(), QString("-1.0e+20"));

        calculator.SetInput("half = 2.5");
        calculator.Commit();
        calculator.ToggleReal();
        QCOMPARE(calculator.Bits(), 8);
        calculator.SetInput("half");
        QCOMPARE(calculator.Result(), QString("2"));
        QCOMPARE(calculator.Flags(), QString("truncated"));
    }

    void ModesCycle()
    {
        Calculator calculator;
        calculator.CycleRadix(1);
        QCOMPARE(calculator.Radix(), 8);
        calculator.CycleRadix(-2);
        QCOMPARE(calculator.Radix(), 16);
        calculator.SetInput("ff");
        QCOMPARE(calculator.Result(), QString("0xFF"));

        calculator.CycleBits();
        QCOMPARE(calculator.Bits(), 64);
        calculator.CycleBits();
        QCOMPARE(calculator.Bits(), 8);
    }
};

QTEST_MAIN(AppTests)
#include "app_tests.moc"
