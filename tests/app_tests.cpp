#include "calculator.h"
#include "statefile.h"
#include "theme.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

// The QML module is built into a static library, so its plugin has to be registered by hand.
Q_IMPORT_QML_PLUGIN(ProgcalcPlugin)

namespace
{

// An item by objectName, searched for through the items it shows: a view's delegates are its
// children there but not as QObjects, where findChild looks.
QQuickItem *FindItem(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name)
    {
        return item;
    }
    for (QQuickItem *child : item->childItems())
    {
        if (QQuickItem *found = FindItem(child, name))
        {
            return found;
        }
    }
    return nullptr;
}

} // namespace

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
        // A theme of its own, not the desktop's: no colors.toml, so the built-in palette.
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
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
        QObject *bitPad = engine.rootObjects().value(0)->findChild<QObject *>("bitPad");
        QVERIFY(bitPad);
        bitPad->setProperty("hoveredBit", 63);
        bitPad->setProperty("selectionHigh", 62);
        bitPad->setProperty("selectionLow", 52);
        calculator.SetInput("2.5");
        // And as a float.
        calculator.SetBits(32);
        bitPad->setProperty("hoveredBit", 31);
        bitPad->setProperty("selectionHigh", 30);
        bitPad->setProperty("selectionLow", 23);
        calculator.SetBits(64);

        // Both lists, with something in them and with a variable of each kind.
        calculator.SetInput("half = 0.5");
        calculator.Commit();
        calculator.ToggleReal();
        calculator.SetInput("x = 5");
        calculator.Commit();
        QTest::qWait(20);
        calculator.ForgetVariable("x");

        QObject *shortcuts = engine.rootObjects().value(0)->findChild<QObject *>("shortcuts");
        QVERIFY(shortcuts);
        QMetaObject::invokeMethod(shortcuts, "open");
        QTest::qWait(20);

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

        // The desktop's own theme, so the screenshots look as the app will.
        Theme theme;
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        const auto save = [&](const QString &name) {
            QTest::qWait(50);
            const QImage image = window->grabWindow();
            QVERIFY2(image.save(directory + "/" + name + ".png"),
                     qPrintable(QString("%1: grabbed %2x%3").arg(name).arg(image.width()).arg(image.height())));
        };

        calculator.SetInput("field(0xDEADBEEF, 15, 8) << 4");
        save("result");

        calculator.Commit();
        calculator.SetRadix(16);
        save("committed-hex");

        QObject *bitPad = engine.rootObjects().value(0)->findChild<QObject *>("bitPad");
        QVERIFY(bitPad);
        bitPad->setProperty("hoveredBit", 7);
        save("bit-hover");
        bitPad->setProperty("hoveredBit", -1);
        bitPad->setProperty("selectionHigh", 11);
        bitPad->setProperty("selectionLow", 4);
        save("bit-selection");
        calculator.SetBits(64);
        calculator.SetInput("-1");
        bitPad->setProperty("selectionHigh", 63);
        bitPad->setProperty("selectionLow", 0);
        save("bit-selection-64");
        calculator.SetBits(32);
        QMetaObject::invokeMethod(bitPad, "clearSelection");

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

        // A few things to show in the history and variables.
        calculator.SetInput("mask = 0xFF00");
        calculator.Commit();
        calculator.SetInput("mask >> 8 | 0x0F");
        calculator.Commit();
        calculator.SetInput("rol(mask, 4)");
        calculator.Commit();
        calculator.SetInput("");
        QObject *root = engine.rootObjects().value(0);
        save("history");
        root->findChild<QObject *>("clearHistory")->setProperty("confirming", true);
        save("history-clear");
        root->findChild<QObject *>("clearHistory")->setProperty("confirming", false);

        // The fields of a layout, the picker, a field's value being typed, and a layout being
        // written.
        calculator.SetBits(32);
        save("fields-empty");
        calculator.SetLayoutName("x86 EFLAGS");
        calculator.SetInput("0x3246");
        save("fields-eflags");
        bitPad->setProperty("highlightHigh", 13);
        bitPad->setProperty("highlightLow", 12);
        save("fields-highlight");
        bitPad->setProperty("highlightHigh", -1);
        bitPad->setProperty("highlightLow", -1);
        QObject *fieldChips = root->findChild<QObject *>("fieldChips");
        QVERIFY(fieldChips);
        QObject *layoutMenu = root->findChild<QObject *>("layoutMenu");
        QVERIFY(layoutMenu);
        QMetaObject::invokeMethod(layoutMenu, "open");
        QTest::qWait(300);
        save("fields-picker");
        QMetaObject::invokeMethod(layoutMenu, "close");
        QTest::qWait(300);
        // With more layouts than there is room for.
        for (int i = 0; i < 14; ++i)
        {
            calculator.SaveLayout(QString("Register %1").arg(i), "A[0]", "");
        }
        calculator.SetLayoutName("x86 EFLAGS");
        QMetaObject::invokeMethod(layoutMenu, "open");
        QTest::qWait(300);
        save("fields-picker-long");
        QMetaObject::invokeMethod(layoutMenu, "close");
        QTest::qWait(300);
        for (int i = 0; i < 14; ++i)
        {
            calculator.DeleteLayout(QString("Register %1").arg(i));
        }
        auto *iopl = FindItem(window->contentItem(), "field IOPL");
        QVERIFY(iopl);
        QTest::mouseClick(window, Qt::LeftButton, {},
                          iopl->mapToScene(QPointF(iopl->width() / 2, iopl->height() / 2)).toPoint());
        QTest::qWait(300);
        save("fields-value");
        QMetaObject::invokeMethod(root->findChild<QObject *>("fieldEditor"), "close");
        QTest::qWait(300);
        QMetaObject::invokeMethod(fieldChips, "write", Q_ARG(QVariant, "UART control"),
                                  Q_ARG(QVariant, "EN[0] MODE[3:1] DIV[15:8]"), Q_ARG(QVariant, ""));
        QTest::qWait(300);
        save("fields-writing");
        QMetaObject::invokeMethod(fieldChips, "write", Q_ARG(QVariant, "UART control"),
                                  Q_ARG(QVariant, "EN[0] MODE[3:1] DIV[15:3]"), Q_ARG(QVariant, ""));
        QTest::qWait(300);
        save("fields-writing-error");
        QMetaObject::invokeMethod(root->findChild<QObject *>("layoutEditor"), "close");
        QTest::qWait(300);
        calculator.SetInput("");

        // Fields shown through views, and written with them.
        const QString sensor = "ADDR[31:0] as ip4 MODE[34:32] as {0 idle, 1 rx, 2 tx} "
                               "TEMP[47:36] as (x * 0.0625 - 40) \"°C\" STAMP[63:48] as signed";
        calculator.SaveLayout("Sensor", sensor, "");
        calculator.SetBits(64);
        calculator.SetLayoutName("Sensor");
        calculator.SetInput("0xFFF4_3F01_C0A8_010A");
        save("fields-views");
        QMetaObject::invokeMethod(fieldChips, "write", Q_ARG(QVariant, "Sensor"), Q_ARG(QVariant, sensor),
                                  Q_ARG(QVariant, "Sensor"));
        QTest::qWait(300);
        save("fields-views-writing");
        // A long spec wraps onto more lines rather than scrolling out of sight.
        auto *spec = FindItem(window->contentItem(), "layoutSpec");
        QVERIFY(spec);
        const qreal tall = spec->height();
        spec->setProperty("text", "EN[0]");
        QTest::qWait(50);
        QVERIFY2(spec->height() < tall, QByteArray::number(spec->height()) + " " + QByteArray::number(tall));
        QMetaObject::invokeMethod(root->findChild<QObject *>("layoutEditor"), "close");
        QTest::qWait(300);
        calculator.DeleteLayout("Sensor");
        calculator.SetLayoutName("");
        calculator.SetInput("");

        // Compared against a pinned value, with a layout to show a field that changed.
        calculator.SetRadix(16);
        calculator.SetBits(32);
        calculator.SetLayoutName("x86 EFLAGS");
        calculator.SetInput("0x3246");
        calculator.TogglePin();
        calculator.SetInput("0x1287");
        save("compare");
        bitPad->setProperty("hoveredBit", 6);
        save("compare-hover");
        bitPad->setProperty("hoveredBit", -1);
        calculator.Unpin();
        calculator.SetLayoutName("");

        calculator.SetRadix(10);
        calculator.ToggleReal();
        calculator.SetInput("(1/255)*45");
        save("real");
        calculator.SetBits(32);
        calculator.SetInput("0.1 + 0.2");
        save("real-float");
        calculator.SetBits(64);

        QMetaObject::invokeMethod(engine.rootObjects().value(0)->findChild<QObject *>("shortcuts"), "open");
        // Past the overlay's opening animation.
        QTest::qWait(400);
        save("shortcuts");
    }

    // Hovering or selecting changes the details line under the bits; the bits must not move.
    void BitPadStaysPutWhileHovered()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *pad = window->findChild<QQuickItem *>("bitPad");
        auto *cells = window->findChild<QQuickItem *>("cellArea");
        QVERIFY(pad && cells);

        const auto position = [&] { return cells->mapToScene(QPointF(0, 0)); };
        QTest::qWait(50);
        const QPointF resting = position();
        const qreal width = pad->width();
        for (const auto &[hovered, high, low] : {std::tuple{7, -1, -1}, std::tuple{-1, 11, 4}, std::tuple{31, -1, -1}})
        {
            pad->setProperty("hoveredBit", hovered);
            pad->setProperty("selectionHigh", high);
            pad->setProperty("selectionLow", low);
            for (int frame = 0; frame < 10; ++frame)
            {
                QTest::qWait(20);
                QCOMPARE(position(), resting);
                QCOMPARE(pad->width(), width);
            }
        }

        // Hovering, even the 64-bit word's top bit with its longest details, doesn't move what is
        // below the bits either. (A selection may: it is made on purpose.)
        pad->setProperty("selectionHigh", -1);
        pad->setProperty("selectionLow", -1);
        calculator.SetBits(64);
        calculator.SetInput("-1");
        auto *panels = window->findChild<QQuickItem *>("operations");
        QVERIFY(panels);
        const auto panelsTop = [&] { return panels->mapToScene(QPointF(0, 0)).y(); };
        pad->setProperty("hoveredBit", -1);
        QTest::qWait(50);
        const qreal top = panelsTop();
        for (int hovered : {0, 31, 63, -1})
        {
            pad->setProperty("hoveredBit", hovered);
            QTest::qWait(30);
            QCOMPARE(panelsTop(), top);
        }
        // And the panels stay inside the window.
        QVERIFY(panels->mapToScene(QPointF(0, panels->height())).y() <= window->height());

        // A layout's fields are named in the details too, IOPL's with its bits and value, the
        // longest of x86 EFLAGS'; hovering any of them still moves nothing.
        calculator.SetLayoutName("x86 EFLAGS");
        for (int bits : {32, 64})
        {
            calculator.SetBits(bits);
            calculator.SetInput("-1");
            pad->setProperty("hoveredBit", -1);
            QTest::qWait(50);
            const qreal fieldsTop = panelsTop();
            for (int hovered : {0, 12, 13, 21, bits - 1, -1})
            {
                pad->setProperty("hoveredBit", hovered);
                QTest::qWait(30);
                QCOMPARE(panelsTop(), fieldsTop);
            }
        }
    }

    // Writing a layout and typing a field's value, with the keyboard, as someone would.
    void FieldsPanelWritesLayoutsAndTakesValues()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        calculator.SetRadix(16);
        calculator.SetInput("0xF0F");
        QTest::qWait(50);

        // keyClicks takes only widgets.
        const auto type = [window](const char *text) {
            for (const char *c = text; *c != '\0'; ++c)
            {
                QTest::keyClick(window, *c);
            }
        };
        QObject *fieldChips = window->findChild<QObject *>("fieldChips");
        QVERIFY(fieldChips);
        QMetaObject::invokeMethod(fieldChips, "write", Q_ARG(QVariant, ""), Q_ARG(QVariant, ""), Q_ARG(QVariant, ""));
        QTest::qWait(20);
        type("UART");
        QTest::keyClick(window, Qt::Key_Return);
        type("EN[0] DIV[11:4]");
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(20);
        QCOMPARE(calculator.LayoutName(), QString("UART"));
        QTRY_VERIFY(!window->findChild<QObject *>("layoutEditor")->property("visible").toBool());

        auto *value = FindItem(window->contentItem(), "field DIV");
        QVERIFY(value);
        QTRY_VERIFY(value->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, {},
                          value->mapToScene(QPointF(value->width() / 2, value->height() / 2)).toPoint());
        QTest::qWait(20);
        // The value is selected, so typing replaces it.
        type("A5");
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(calculator.Input(), QString("A5F"));
        // Too wide for 8 bits: nothing changes. Setting the field made the rows again.
        QTRY_VERIFY(!window->findChild<QObject *>("fieldEditor")->property("visible").toBool());
        value = FindItem(window->contentItem(), "field DIV");
        QVERIFY(value);
        QTest::mouseClick(window, Qt::LeftButton, {},
                          value->mapToScene(QPointF(value->width() / 2, value->height() / 2)).toPoint());
        QTest::qWait(20);
        type("100");
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(calculator.Input(), QString("A5F"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!window->findChild<QObject *>("fieldEditor")->property("visible").toBool());

        // A flag flips with a click, and again: each click makes the rows anew, the clicked one
        // too.
        for (const char *expected : {"A5E", "A5F"})
        {
            auto *flag = FindItem(window->contentItem(), "field EN");
            QVERIFY(flag);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              flag->mapToScene(QPointF(flag->width() / 2, flag->height() / 2)).toPoint());
            QTest::qWait(20);
            QCOMPARE(calculator.Input(), QString(expected));
        }
    }

    // A function key calls the function on the selection, or else on the whole entry, or else on
    // ans, and leaves the cursor where the next argument goes.
    void FunctionKeysCallOnWhatThereIs()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QObject *entry = window->findChild<QObject *>("entry");
        QVERIFY(entry);
        const auto call = [&](const char *name, int arity, bool wraps) {
            QMetaObject::invokeMethod(window, "call", Q_ARG(QVariant, name), Q_ARG(QVariant, arity),
                                      Q_ARG(QVariant, wraps));
        };
        const auto cursor = [&] { return entry->property("cursorPosition").toInt(); };

        // Nothing yet: an empty call, the cursor inside.
        call("bit", 1, false);
        QCOMPARE(calculator.Input(), QString("bit()"));
        QCOMPARE(cursor(), 4);

        // The whole entry; the cursor after the call, or at the next argument.
        calculator.SetInput("0xF0 + 1");
        call("popcount", 1, true);
        QCOMPARE(calculator.Input(), QString("popcount(0xF0 + 1)"));
        QCOMPARE(cursor(), 18);
        calculator.SetInput("0xF0");
        call("rol", 2, true);
        QCOMPARE(calculator.Input(), QString("rol(0xF0, )"));
        QCOMPARE(cursor(), 10);

        // The selection only.
        calculator.SetInput("1 + 0xF0");
        QMetaObject::invokeMethod(entry, "select", Q_ARG(int, 4), Q_ARG(int, 8));
        call("clz", 1, true);
        QCOMPARE(calculator.Input(), QString("1 + clz(0xF0)"));

        // An empty entry after a result works on ans.
        calculator.Commit();
        call("bswap", 1, true);
        QCOMPARE(calculator.Input(), QString("bswap(ans)"));
    }

    // The window opens as tall as its content, and grows when the content outgrows it, so the
    // operations are never cut off.
    void WindowFitsItsContent()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(50);
        const int opened = window->height();
        // Shorter than the fixed 860 it once opened at, with nothing stretched to fill it.
        QVERIFY2(opened < 860, QByteArray::number(opened));

        auto *operations = window->findChild<QQuickItem *>("operations");
        auto *pad = window->findChild<QQuickItem *>("bitPad");
        QVERIFY(operations && pad);
        const auto inside = [&] {
            return operations->mapToScene(QPointF(0, operations->height())).y() <= window->height();
        };
        QVERIFY(inside());
        // The biggest the content gets: a 64-bit word, a layout with two lines of fields, and a
        // selection with its buttons.
        calculator.SetBits(64);
        calculator.SetLayoutName("x86 EFLAGS");
        calculator.SetInput("-1");
        pad->setProperty("selectionHigh", 15);
        pad->setProperty("selectionLow", 8);
        QTest::qWait(50);
        QVERIFY(inside());
        QVERIFY(window->height() >= opened);
    }

    void PinComparesTheResult()
    {
        Calculator calculator;
        QVERIFY(!calculator.Pinned());
        QVERIFY(calculator.Compare().isEmpty());
        calculator.SetRadix(16);
        calculator.SetInput("0xF0");
        calculator.TogglePin();
        QVERIFY(calculator.Pinned());
        QCOMPARE(calculator.Compare().value("count").toInt(), 0);
        QCOMPARE(calculator.PinBitString(), calculator.BitString());

        // 0xF0 to 0x1E3: bits 8, 1 and 0 on, bit 4 off.
        calculator.SetInput("0x1E3");
        const QVariantMap compare = calculator.Compare();
        QCOMPARE(compare.value("pin").toString(), QString("0x0000_00F0"));
        QCOMPARE(compare.value("xor").toString(), QString("0x0000_0113"));
        QCOMPARE(compare.value("count").toInt(), 4);
        QCOMPARE(compare.value("differ").toString(), QString("8 4 1:0"));
        QCOMPARE(compare.value("on").toString(), QString("8 1:0"));
        QCOMPARE(compare.value("off").toString(), QString("4"));
        // A run of bits says what it was, when it differs.
        QCOMPARE(calculator.BitRange(7, 4).value("was").toString(), QString("0xF"));
        QCOMPARE(calculator.BitRange(7, 5).value("was").toString(), QString());

        // pin is a name in expressions, and listed with ans.
        calculator.SetInput("pin ^ 0xFF");
        QCOMPARE(calculator.Result(), QString("0xF"));
        QCOMPARE(calculator.VariableList().at(1).toMap().value("name").toString(), QString("pin"));

        // A field says what it was.
        calculator.SetLayoutName("RGB565");
        calculator.SetInput("0x1E3");
        for (const QVariant &each : calculator.FieldList())
        {
            const QVariantMap field = each.toMap();
            if (field.value("name") == "G")
            {
                QVERIFY(field.value("changed").toBool());
                QCOMPARE(field.value("was").toString(), QString("0x7"));
            }
            if (field.value("name") == "R")
            {
                QVERIFY(!field.value("changed").toBool());
            }
        }

        // The pin is read as ans is: in real mode as a double.
        calculator.ToggleReal();
        QCOMPARE(calculator.VariableList().at(1).toMap().value("value").toString(), QString("240.0"));
        calculator.ToggleReal();

        // Forgetting pin, or Ctrl+P again, unpins.
        calculator.ForgetVariable("pin");
        QVERIFY(!calculator.Pinned());
        calculator.SetInput("pin");
        QVERIFY(!calculator.Message().isEmpty());

        // A history entry pins its value and says where it came from.
        calculator.SetRadix(10);
        calculator.SetInput("6 * 7");
        calculator.Commit();
        calculator.SetInput("50");
        calculator.PinHistoryEntry(calculator.HistoryList().first().toMap().value("index").toInt());
        QCOMPARE(calculator.Compare().value("label").toString(), QString("6 * 7"));
        QCOMPARE(calculator.Compare().value("pin").toString(), QString("0x0000_002A"));
        calculator.TogglePin();
        QVERIFY(!calculator.Pinned());
    }

    // Pinning from the window: a history entry's pin, and Ctrl+P.
    void PinningFromTheWindow()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        calculator.SetInput("0xFF");
        calculator.Commit();
        calculator.SetInput("0x0F");
        QTest::qWait(50);

        // The pin shows while its row is hovered.
        auto *pin = FindItem(window->contentItem(), "pin 0");
        QVERIFY(pin);
        const QPoint at = pin->mapToScene(QPointF(pin->width() / 2, pin->height() / 2)).toPoint();
        QTest::mouseMove(window, at);
        QTest::qWait(20);
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
        QTRY_VERIFY(calculator.Pinned());
        QCOMPARE(calculator.Compare().value("off").toString(), QString("7:4"));
        auto *compare = window->findChild<QQuickItem *>("compare");
        QVERIFY(compare);
        QTRY_VERIFY(compare->isVisible());

        QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier);
        QVERIFY(!calculator.Pinned());
        QTRY_VERIFY(!compare->isVisible());
        QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier);
        QVERIFY(calculator.Pinned());
        QCOMPARE(calculator.Compare().value("count").toInt(), 0);
    }

    void FloatModeTakesFloatsOrDoubles()
    {
        Calculator calculator;
        calculator.ToggleReal();
        QCOMPARE(calculator.Bits(), 64);
        QCOMPARE(calculator.LayoutName(), QString("IEEE double"));

        calculator.SetBits(32);
        QCOMPARE(calculator.Bits(), 32);
        QCOMPARE(calculator.LayoutName(), QString("IEEE float"));
        calculator.SetInput("0.1 + 0.2");
        QCOMPARE(calculator.Result(), QString("0.3"));
        QCOMPARE(calculator.Hex(), QString("0x3E99_999A"));
        QCOMPARE(calculator.BitString().size(), 32);
        QCOMPARE(calculator.F64Fields(), QString("sign 0  exp -2  mant 0x19999A"));
        QCOMPARE(calculator.FieldList().size(), 3);

        // Flipping the sign bit flips the float's sign.
        calculator.FlipBit(31);
        QCOMPARE(calculator.Result(), QString("-0.3"));

        // Sizes that aren't a float's or a double's are passed over.
        calculator.SetBits(8);
        QCOMPARE(calculator.Bits(), 32);

        // Back to doubles, the entry is worked out again in them.
        calculator.SetInput("0.1 + 0.2");
        calculator.SetBits(64);
        QCOMPARE(calculator.Result(), QString("0.30000000000000004"));
        calculator.CycleBits();
        QCOMPARE(calculator.Bits(), 32);

        // Integer mode keeps its own word, and float mode its size, also between runs.
        calculator.ToggleReal();
        QCOMPARE(calculator.Bits(), 32);
        calculator.SetBits(16);
        calculator.ToggleReal();
        QCOMPARE(calculator.Bits(), 32);
        Calculator restored;
        restored.RestoreState(calculator.SaveState());
        QVERIFY(restored.Real());
        QCOMPARE(restored.Bits(), 32);
        restored.ToggleReal();
        QCOMPARE(restored.Bits(), 16);
    }

    void FieldsShowTheirViews()
    {
        Calculator calculator;
        calculator.SetRadix(16);
        QCOMPARE(calculator.SaveLayout("Packet", "SRC[31:0] as ip4 TTL[39:32] as (x * 2) \"hops\"", ""), QString());
        calculator.SetBits(64);
        calculator.SetLayoutName("Packet");
        calculator.SetInput("0x15_C0A8_010A");
        const auto field = [&](const QString &name) {
            for (const QVariant &each : calculator.FieldList())
            {
                if (each.toMap().value("name") == name)
                {
                    return each.toMap();
                }
            }
            return QVariantMap();
        };
        QCOMPARE(field("SRC").value("view").toString(), QString("192.168.1.10"));
        QVERIFY(field("SRC").value("typesView").toBool());
        QCOMPARE(field("TTL").value("view").toString(), QString("42 hops"));
        QVERIFY(!field("TTL").value("typesView").toBool());

        // Set in the view's form, or as a number.
        QCOMPARE(calculator.SetField(31, 0, "10.0.0.1"), QString());
        QCOMPARE(field("SRC").value("view").toString(), QString("10.0.0.1"));
        QCOMPARE(calculator.SetField(31, 0, "0x7F000001"), QString());
        QCOMPARE(field("SRC").value("view").toString(), QString("127.0.0.1"));

        // Pinned, it says what it was.
        calculator.TogglePin();
        QCOMPARE(calculator.SetField(31, 0, "10.0.0.1"), QString());
        QCOMPARE(field("SRC").value("wasView").toString(), QString("127.0.0.1"));
        calculator.Unpin();

        // The editor previews a view, and says when an expression can't be worked out.
        const QVariantMap check = calculator.CheckLayout("Bad", "A[7:0] as (x / NOPE)", "");
        QCOMPARE(check.value("specError").toString(), QString());
        QVERIFY(!check.value("fields").toList().first().toMap().value("viewError").toString().isEmpty());
        QCOMPARE(calculator.CheckLayout("Bad", "A[7:0] as ip4", "").value("specError").toString(),
                 QString("ip4 needs 32 bits; A[7:0] has 8"));

        // The built-in time layout, in UTC.
        calculator.SetBits(32);
        calculator.SetLayoutName("Unix time");
        calculator.SetInput("0x693D7295");
        QCOMPARE(field("TIME").value("view").toString(), QString("2025-12-13 14:05:09 UTC"));
        QCOMPARE(calculator.SetField(31, 0, "1970-01-02"), QString());
        QCOMPARE(calculator.Result(), QString("0x15180"));
    }

    // However many layouts there are, the picker stays in the window and New layout… in view.
    void LayoutPickerFitsTheWindow()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        for (int i = 0; i < 20; ++i)
        {
            QCOMPARE(calculator.SaveLayout(QString("Register %1").arg(i), "A[0]", ""), QString());
        }
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *picker = window->findChild<QObject *>("layoutMenu");
        QVERIFY(picker);
        QMetaObject::invokeMethod(picker, "open");
        QTRY_VERIFY(picker->property("opened").toBool());
        auto *menu = qvariant_cast<QQuickItem *>(picker->property("contentItem"));
        QVERIFY(menu);
        const QRectF shown = menu->mapRectToScene(QRectF(0, 0, menu->width(), menu->height()));
        QVERIFY2(shown.top() >= 0 && shown.bottom() <= window->height(),
                 QByteArray::number(shown.top()) + " to " + QByteArray::number(shown.bottom()) + " in " +
                     QByteArray::number(window->height()));

        auto *newLayout = FindItem(window->contentItem(), "newLayout");
        QVERIFY(newLayout);
        const QPoint at = newLayout->mapToScene(QPointF(newLayout->width() / 2, newLayout->height() / 2)).toPoint();
        QVERIFY(at.y() > 0 && at.y() < window->height());
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
        auto *editor = window->findChild<QObject *>("layoutEditor");
        QVERIFY(editor);
        QTRY_VERIFY(editor->property("opened").toBool());
    }

    // The picker opens over the operation keys; picking a layout mustn't press the key below it.
    void PickingALayoutPressesNothingBelow()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *picker = window->findChild<QObject *>("layoutMenu");
        QVERIFY(picker);

        for (const QVariant &layout : calculator.LayoutList())
        {
            const QString name = layout.toMap().value("name").toString();
            QMetaObject::invokeMethod(picker, "open");
            QTRY_VERIFY(picker->property("opened").toBool());
            QTest::qWait(50);
            auto *row = FindItem(window->contentItem(), "layout " + name);
            QVERIFY2(row, qPrintable(name));
            const QPoint at = row->mapToScene(QPointF(row->width() / 3, row->height() / 2)).toPoint();
            QTest::mouseClick(window, Qt::LeftButton, {}, at);
            QTRY_VERIFY(!picker->property("opened").toBool());
            QCOMPARE(calculator.LayoutName(), name);
            QVERIFY2(calculator.Input().isEmpty(), qPrintable(name + ": " + calculator.Input()));
        }

        // A row's own action still takes its click: copy on a built-in layout starts writing one.
        const QString builtIn = calculator.LayoutList().first().toMap().value("name").toString();
        QMetaObject::invokeMethod(picker, "open");
        QTRY_VERIFY(picker->property("opened").toBool());
        QTest::qWait(50);
        auto *row = FindItem(window->contentItem(), "layout " + builtIn);
        QVERIFY(row);
        const QPoint rowMiddle = row->mapToScene(QPointF(row->width() / 3, row->height() / 2)).toPoint();
        QTest::mouseMove(window, rowMiddle);
        QTest::qWait(50);
        const QPoint copy = row->mapToScene(QPointF(row->width() - 14, row->height() / 2)).toPoint();
        QTest::mouseMove(window, copy);
        QTest::qWait(20);
        QTest::mouseClick(window, Qt::LeftButton, {}, copy);
        auto *editor = window->findChild<QObject *>("layoutEditor");
        QVERIFY(editor);
        QTRY_VERIFY(editor->property("opened").toBool());
        // Copying picks nothing, and presses nothing below.
        QCOMPARE(calculator.LayoutName(), calculator.LayoutList().last().toMap().value("name").toString());
        QVERIFY2(calculator.Input().isEmpty(), qPrintable(calculator.Input()));
        QMetaObject::invokeMethod(editor, "close");
        QTRY_VERIFY(!editor->property("opened").toBool());

        // A click outside closes the menu, and presses nothing there.
        QMetaObject::invokeMethod(picker, "open");
        QTRY_VERIFY(picker->property("opened").toBool());
        QTest::qWait(50);
        auto *menu = qvariant_cast<QQuickItem *>(picker->property("contentItem"));
        QVERIFY(menu);
        const QRectF shown = menu->mapRectToScene(QRectF(0, 0, menu->width(), menu->height()));
        const QPoint outside(int(shown.right()) + 40, int(shown.bottom()) - 10);
        QTest::mouseClick(window, Qt::LeftButton, {}, outside);
        QTRY_VERIFY(!picker->property("opened").toBool());
        QVERIFY2(calculator.Input().isEmpty(), qPrintable(calculator.Input()));
    }

    // Hovering a row shows its ×; clicking it removes the row. The lists' scroll bars run down
    // the right edge, where the × is.
    void ForgettingFromTheWindow()
    {
        for (const int variables : {1, 30})
        {
            QTemporaryDir themeDirectory;
            Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
            Calculator calculator;
            for (int i = 0; i < variables; ++i)
            {
                calculator.SetInput(QString("v%1 = %1").arg(i, 2, 10, QChar('0')));
                calculator.Commit();
            }
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("calculator", &calculator);
            engine.rootContext()->setContextProperty("theme", &theme);
            engine.load(QUrl("qrc:/Progcalc/Main.qml"));
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
            QVERIFY(window);
            QVERIFY(QTest::qWaitForWindowExposed(window));
            QTest::qWait(50);

            const auto clickForget = [window](const QString &rowName, const QString &forgetName) {
                auto *row = FindItem(window->contentItem(), rowName);
                QVERIFY2(row, qPrintable(rowName));
                QTest::mouseMove(window, row->mapToScene(QPointF(row->width() / 3, row->height() / 2)).toPoint());
                QTest::qWait(50);
                auto *forget = FindItem(window->contentItem(), forgetName);
                QVERIFY2(forget, qPrintable(forgetName));
                const QPoint at = forget->mapToScene(QPointF(forget->width() / 2, forget->height() / 2)).toPoint();
                QTest::mouseMove(window, at);
                QTest::qWait(50);
                QTest::mouseClick(window, Qt::LeftButton, {}, at);
            };

            clickForget("variable v00", "forget v00");
            QTRY_VERIFY(!FindItem(window->contentItem(), "variable v00"));
            QCOMPARE(calculator.VariableList().size(), variables);
            QVERIFY2(calculator.Input().isEmpty(), qPrintable(calculator.Input()));

            const int entries = calculator.HistoryList().size();
            const QString newest = calculator.HistoryList().first().toMap().value("index").toString();
            clickForget("history " + newest, "forget " + newest);
            QTRY_COMPARE(calculator.HistoryList().size(), entries - 1);
            QVERIFY(!FindItem(window->contentItem(), "history " + newest));
            QVERIFY2(calculator.Input().isEmpty(), qPrintable(calculator.Input()));
        }
    }

    void LayoutsShowTheirFields()
    {
        Calculator calculator;
        QSignalSpy layoutsChanged(&calculator, &Calculator::LayoutsChanged);
        QVERIFY(calculator.FieldList().isEmpty());
        QCOMPARE(calculator.BitFields().size(), 32);
        QVERIFY(calculator.LayoutList().size() >= 6);

        calculator.SetRadix(16);
        calculator.SetInput("0x3246");
        calculator.SetLayoutName("x86 EFLAGS");
        QCOMPARE(calculator.LayoutName(), QString("x86 EFLAGS"));
        QCOMPARE(layoutsChanged.count(), 1);
        const QVariantList fields = calculator.FieldList();
        // Highest first: ID[21] down to CF[0].
        QCOMPARE(fields.first().toMap().value("name").toString(), QString("ID"));
        QCOMPARE(fields.last().toMap().value("name").toString(), QString("CF"));
        const auto field = [&](const QString &name) {
            for (const QVariant &each : calculator.FieldList())
            {
                if (each.toMap().value("name") == name)
                {
                    return each.toMap();
                }
            }
            return QVariantMap{};
        };
        QCOMPARE(field("IOPL").value("value").toString(), QString("0x3"));
        QCOMPARE(field("IOPL").value("dec").toString(), QString("3"));
        QCOMPARE(field("IOPL").value("width").toInt(), 2);
        QCOMPARE(field("ZF").value("dec").toString(), QString("1"));
        QCOMPARE(field("CF").value("dec").toString(), QString("0"));
        // Neighbours take turns with the colors.
        QVERIFY(fields.at(0).toMap().value("color") != fields.at(1).toMap().value("color"));
        // Bit 12 is in IOPL; bit 1 is in no field.
        const QVariantList owners = calculator.BitFields();
        QCOMPARE(fields.at(owners.at(12).toInt()).toMap().value("name").toString(), QString("IOPL"));
        QCOMPARE(owners.at(1).toInt(), -1);

        // A field above the word is left out; one across its top is cut to it.
        calculator.SetBits(16);
        QVERIFY(field("ID").isEmpty());
        calculator.SetLayoutName("IEEE float");
        QCOMPARE(field("MANT").value("high").toInt(), 15);
        QVERIFY(field("MANT").value("clipped").toBool());
        QVERIFY(field("SIGN").isEmpty());

        // An unknown name picks none.
        calculator.SetLayoutName("no such layout");
        QCOMPARE(calculator.LayoutName(), QString());
    }

    void FieldsTakeTypedValues()
    {
        Calculator calculator;
        calculator.SetRadix(16);
        calculator.SetInput("0x3246");
        QCOMPARE(calculator.SetField(13, 12, "1"), QString());
        QCOMPARE(calculator.Input(), QString("1246"));
        // Typed in the current base, as an expression, with ans and the variables.
        QCOMPARE(calculator.SetField(7, 0, "A0 | 5"), QString());
        QCOMPARE(calculator.Input(), QString("12A5"));
        // A negative value is the run's two's complement.
        QCOMPARE(calculator.SetField(3, 0, "-1"), QString());
        QCOMPARE(calculator.Input(), QString("12AF"));
        QVERIFY(calculator.SetField(3, 0, "-9").contains("doesn't fit in 4 bits: the most is 0xF"));
        QVERIFY(calculator.SetField(13, 12, "4").contains("doesn't fit in 2 bits"));
        QVERIFY(!calculator.SetField(13, 12, "1 +").isEmpty());
        QVERIFY(!calculator.SetField(32, 12, "1").isEmpty());
        QCOMPARE(calculator.Input(), QString("12AF"));

        // In real mode, the double's own bits: an exponent of 0x400 makes 1.0 into 2.0.
        calculator.ToggleReal();
        calculator.SetInput("1.0");
        QCOMPARE(calculator.SetField(62, 52, "400"), QString());
        QCOMPARE(calculator.Input(), QString("2.0"));
    }

    void LayoutsAreWrittenAndKept()
    {
        Calculator calculator;
        QVariantMap check = calculator.CheckLayout("", "EN[0] MODE[3:1]", "");
        QCOMPARE(check.value("nameError").toString(), QString("Give it a name"));
        QCOMPARE(check.value("specError").toString(), QString());
        QCOMPARE(check.value("fields").toList().first().toMap().value("name").toString(), QString("MODE"));
        check = calculator.CheckLayout("IEEE float", "EN[0", "");
        QVERIFY(check.value("nameError").toString().contains("built in"));
        QVERIFY(check.value("specError").toString().startsWith("Can't read 'EN[0'"));
        QVERIFY(!calculator.SaveLayout("UART", "EN[0] EN[1]", "").isEmpty());

        QCOMPARE(calculator.SaveLayout("  UART ", "EN[0]   MODE[3:1]", ""), QString());
        QCOMPARE(calculator.LayoutName(), QString("UART"));
        QCOMPARE(calculator.FieldList().size(), 2);
        QVERIFY(calculator.CheckLayout("UART", "A[0]", "").value("nameError").toString().contains("already"));
        // Renaming it keeps one layout.
        const int count = calculator.LayoutList().size();
        QCOMPARE(calculator.SaveLayout("UART control", "EN[0] MODE[3:1] DIV[15:8]", "UART"), QString());
        QCOMPARE(calculator.LayoutList().size(), count);
        QCOMPARE(calculator.LayoutList().last().toMap().value("spec").toString(), QString("EN[0] MODE[3:1] DIV[15:8]"));
        QVERIFY(!calculator.LayoutList().last().toMap().value("builtIn").toBool());

        // Kept between runs, with the one shown; a damaged one is left out.
        QJsonObject state = calculator.SaveState();
        QJsonArray layouts = state.value("layouts").toArray();
        layouts.append(QJsonObject{{"name", "Broken"}, {"spec", "A[0"}});
        layouts.append(QJsonObject{{"name", "RGB565"}, {"spec", "A[0]"}});
        state.insert("layouts", layouts);
        Calculator restored;
        restored.RestoreState(state);
        QCOMPARE(restored.LayoutName(), QString("UART control"));
        QCOMPARE(restored.LayoutList().size(), count);
        QCOMPARE(restored.FieldList().size(), 3);

        // Real mode shows the double, and gives the picked layout back after.
        restored.ToggleReal();
        QCOMPARE(restored.LayoutName(), QString("IEEE double"));
        QCOMPARE(restored.FieldList().size(), 3);
        QCOMPARE(restored.FieldList().first().toMap().value("name").toString(), QString("SIGN"));
        QCOMPARE(restored.SaveState().value("layout").toString(), QString("UART control"));
        restored.ToggleReal();
        QCOMPARE(restored.LayoutName(), QString("UART control"));

        restored.DeleteLayout("UART control");
        QCOMPARE(restored.LayoutName(), QString());
        QCOMPARE(restored.LayoutList().size(), count - 1);
        // Built-in layouts stay.
        restored.DeleteLayout("RGB565");
        QCOMPARE(restored.LayoutList().size(), count - 1);
    }

    void FlippingABitRewritesTheEntry()
    {
        Calculator calculator;
        calculator.SetRadix(16);
        calculator.SetInput("0xF0");
        calculator.FlipBit(0);
        QCOMPARE(calculator.Input(), QString("F1"));
        QCOMPARE(calculator.Hex(), QString("0x0000_00F1"));
        // Outside the word, nothing changes.
        calculator.FlipBit(32);
        QCOMPARE(calculator.Input(), QString("F1"));

        calculator.SetRadix(10);
        calculator.SetSigned(true);
        calculator.SetInput("0");
        calculator.FlipBit(31);
        QCOMPARE(calculator.Input(), QString("-2147483648"));

        // In real mode the bits are the double's: flipping the sign negates it.
        calculator.ToggleReal();
        calculator.SetInput("1.5");
        calculator.FlipBit(63);
        QCOMPARE(calculator.Input(), QString("-1.5"));
    }

    void BitRangesReadAsNumbers()
    {
        Calculator calculator;
        calculator.SetInput("0xBE0");
        const QVariantMap field = calculator.BitRange(11, 4);
        QCOMPARE(field.value("width").toInt(), 8);
        QCOMPARE(field.value("hex").toString(), QString("0xBE"));
        QCOMPARE(field.value("dec").toString(), QString("190"));
        QCOMPARE(field.value("signed").toString(), QString("-66"));
        QCOMPARE(field.value("oct").toString(), QString("0o276"));
        QCOMPARE(field.value("ones").toInt(), 6);
        QCOMPARE(field.value("mask").toString(), QString("0x0000_0FF0"));

        const QVariantMap bit = calculator.BitRange(31, 31);
        QCOMPARE(bit.value("weightHex").toString(), QString("0x80000000"));
        QCOMPARE(bit.value("weightDec").toString(), QString("2,147,483,648"));
        QCOMPARE(bit.value("byte").toInt(), 3);
        QCOMPARE(bit.value("byteValue").toString(), QString("0x00"));
        QCOMPARE(calculator.BitRange(7, 7).value("byteValue").toString(), QString("0xE0"));
        QVERIFY(bit.value("signed").toString().isEmpty());

        // Outside the word there is nothing to read.
        QVERIFY(calculator.BitRange(32, 0).isEmpty());
        QVERIFY(calculator.BitRange(3, 4).isEmpty());

        // The whole 64-bit word, whose mask can't be made by shifting.
        calculator.SetBits(64);
        QCOMPARE(calculator.BitRange(63, 0).value("mask").toString(), QString("0xFFFF_FFFF_FFFF_FFFF"));
    }

    void BitRangesChange()
    {
        Calculator calculator;
        calculator.SetRadix(16);
        calculator.SetInput("BE0");
        calculator.ChangeBits(7, 4, "set");
        QCOMPARE(calculator.Input(), QString("BF0"));
        calculator.ChangeBits(11, 8, "clear");
        QCOMPARE(calculator.Input(), QString("F0"));
        calculator.ChangeBits(7, 0, "invert");
        QCOMPARE(calculator.Input(), QString("F"));
        calculator.SetInput("BE0");
        calculator.ChangeBits(11, 4, "extract");
        QCOMPARE(calculator.Input(), QString("BE"));

        // In real mode the run is of the double's bits: clearing the sign makes it positive.
        calculator.SetRadix(10);
        calculator.ToggleReal();
        calculator.SetInput("-2.5");
        calculator.ChangeBits(63, 63, "clear");
        QCOMPARE(calculator.Input(), QString("2.5"));
    }

    void CommitKeepsTheExpressionUntilTheNext()
    {
        Calculator calculator;
        calculator.SetInput("1 + 2");
        calculator.Commit();
        QCOMPARE(calculator.LastExpression(), QString("1 + 2"));
        calculator.SetInput("4");
        QCOMPARE(calculator.LastExpression(), QString("1 + 2"));
        calculator.SetInput("");
        calculator.Clear();
        QCOMPARE(calculator.LastExpression(), QString());
    }

    void HistoryRecallsCommittedExpressions()
    {
        Calculator calculator;
        QVERIFY(!calculator.HistoryPrevious());
        calculator.SetInput("1 + 2");
        calculator.Commit();
        calculator.SetInput("0xFF");
        calculator.Commit();
        // Committing the newest again adds nothing.
        calculator.SetInput("0xFF");
        calculator.Commit();

        calculator.SetInput("4");
        QVERIFY(calculator.HistoryPrevious());
        QCOMPARE(calculator.Input(), QString("0xFF"));
        QVERIFY(calculator.HistoryPrevious());
        QCOMPARE(calculator.Input(), QString("1 + 2"));
        QVERIFY(!calculator.HistoryPrevious());
        QVERIFY(calculator.HistoryNext());
        QCOMPARE(calculator.Input(), QString("0xFF"));
        // Past the newest, what was being typed comes back.
        QVERIFY(calculator.HistoryNext());
        QCOMPARE(calculator.Input(), QString("4"));
        QVERIFY(!calculator.HistoryNext());

        // Typing leaves the history: the next recall starts from the newest again.
        QVERIFY(calculator.HistoryPrevious());
        QVERIFY(calculator.HistoryPrevious());
        calculator.SetInput("5");
        QVERIFY(calculator.HistoryPrevious());
        QCOMPARE(calculator.Input(), QString("0xFF"));
    }

    void ListsShowHistoryAndVariablesInTheCurrentBase()
    {
        Calculator calculator;
        calculator.SetInput("x = 255");
        calculator.Commit();
        calculator.SetInput("x - 256");
        calculator.Commit();
        calculator.SetRadix(16);

        const QVariantList history = calculator.HistoryList();
        QCOMPARE(history.size(), 2);
        // Newest first, the expression rewritten and the result written in HEX.
        const QVariantMap newest = history.at(0).toMap();
        QCOMPARE(newest.value("expression").toString(), QString("x - 100"));
        QCOMPARE(newest.value("result").toString(), QString("0xFFFFFFFF"));
        QCOMPARE(newest.value("entry").toString(), QString("FFFFFFFF"));
        QCOMPARE(history.at(1).toMap().value("expression").toString(), QString("x = FF"));

        calculator.SetSigned(true);
        calculator.SetRadix(10);
        // A negative result is typed with its sign.
        QCOMPARE(calculator.HistoryList().at(0).toMap().value("entry").toString(), QString("-1"));

        const QVariantList variables = calculator.VariableList();
        QCOMPARE(variables.size(), 2);
        QCOMPARE(variables.at(0).toMap().value("name").toString(), QString("ans"));
        QCOMPARE(variables.at(0).toMap().value("value").toString(), QString("-1"));
        QCOMPARE(variables.at(1).toMap().value("name").toString(), QString("x"));
        QCOMPARE(variables.at(1).toMap().value("value").toString(), QString("255"));

        // Recalling one puts it in the entry, and ↑ and ↓ go on from there.
        calculator.RecallHistory(0);
        QCOMPARE(calculator.Input(), QString("x = 255"));
        QVERIFY(calculator.HistoryNext());
        QCOMPARE(calculator.Input(), QString("x - 256"));

        calculator.ForgetVariable("x");
        QCOMPARE(calculator.VariableList().size(), 1);
        // The entry names it, and now can't be read.
        QVERIFY(!calculator.Message().isEmpty());
    }

    void HistoryEntriesCanBeRemoved()
    {
        Calculator calculator;
        for (const char *expression : {"1", "2", "3"})
        {
            calculator.SetInput(expression);
            calculator.Commit();
        }
        calculator.SetInput("9");
        QVERIFY(calculator.HistoryPrevious());

        // "2", by the index HistoryList gives it.
        calculator.ForgetHistoryEntry(calculator.HistoryList().at(1).toMap().value("index").toInt());
        QCOMPARE(calculator.HistoryList().size(), 2);
        QCOMPARE(calculator.HistoryList().at(1).toMap().value("expression").toString(), QString("1"));
        calculator.ForgetHistoryEntry(7);
        QCOMPARE(calculator.HistoryList().size(), 2);

        calculator.ClearHistory();
        QVERIFY(calculator.HistoryList().isEmpty());
        QVERIFY(!calculator.HistoryPrevious());
        QVERIFY(calculator.SaveState().value("history").toArray().isEmpty());
        // Only the history goes.
        QCOMPARE(calculator.AnsEntryForm(), QString("3"));
        QCOMPARE(calculator.LastExpression(), QString("3"));
    }

    // The button asks first; only a second click clears.
    void ClearHistoryButtonAsksFirst()
    {
        QTemporaryDir themeDirectory;
        Theme theme(nullptr, themeDirectory.path(), {}, {}, false);
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        calculator.SetInput("1 + 1");
        calculator.Commit();
        QTest::qWait(50);

        auto *button = window->findChild<QQuickItem *>("clearHistory");
        QVERIFY(button);
        QVERIFY(button->isVisible());
        const QPoint centre = button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, centre);
        QVERIFY(button->property("confirming").toBool());
        QCOMPARE(calculator.HistoryList().size(), 1);
        QTest::mouseClick(window, Qt::LeftButton, {}, centre);
        QVERIFY(calculator.HistoryList().isEmpty());
    }

    void HistoryIsWrittenInTheCurrentBase()
    {
        Calculator calculator;
        calculator.SetInput("255 + 1");
        calculator.Commit();
        calculator.SetRadix(16);
        QVERIFY(calculator.HistoryPrevious());
        QCOMPARE(calculator.Input(), QString("FF + 1"));
    }

    void HistoryKeepsTheNewest()
    {
        Calculator calculator;
        for (int i = 0; i < 205; ++i)
        {
            calculator.SetInput(QString::number(i));
            calculator.Commit();
        }
        int recalled = 0;
        while (calculator.HistoryPrevious())
        {
            ++recalled;
        }
        QCOMPARE(recalled, 200);
        QCOMPARE(calculator.Input(), QString("5"));
    }

    void StateRoundTrips()
    {
        Calculator before;
        before.SetBits(16);
        before.SetSigned(true);
        before.SetInput("mask = 0xFF00");
        before.Commit();
        before.ToggleReal();
        before.SetInput("half = 2.5");
        before.Commit();
        before.SetInput("nan");
        before.Commit();
        before.SetRadix(16);

        // Through text, as the file holds it.
        Calculator after;
        after.RestoreState(QJsonDocument::fromJson(QJsonDocument(before.SaveState()).toJson()).object());
        QCOMPARE(after.Radix(), 16);
        QVERIFY(after.Real());
        QVERIFY(after.IsSigned());
        QVERIFY(after.HasCommitted());
        QCOMPARE(after.LastExpression(), QString("nan"));
        // NaN survives, which a JSON number couldn't hold.
        QCOMPARE(after.AnsEntryForm(), QString("nan"));
        after.SetInput("half");
        QCOMPARE(after.Result(), QString("2.5"));

        // Integer mode returns to the 16-bit word it was in, with its integer variable.
        after.ToggleReal();
        QCOMPARE(after.Bits(), 16);
        after.SetInput("mask");
        QCOMPARE(after.Hex(), QString("0xFF00"));

        after.SetInput("");
        QVERIFY(after.HistoryPrevious());
        QCOMPARE(after.Input(), QString("nan"));
    }

    void StateIgnoresWhatItCantRead()
    {
        Calculator calculator;
        calculator.RestoreState(QJsonObject{{"version", 1},
                                            {"radix", 7},
                                            {"bits", 12},
                                            {"ans", QJsonObject{{"integer", "not hex"}}},
                                            {"variables", QJsonObject{{"x", 5}}},
                                            {"history", QJsonArray{QJsonObject{{"expression", "1"}, {"radix", 3}}}}});
        QCOMPARE(calculator.Radix(), 10);
        QCOMPARE(calculator.Bits(), 32);
        QVERIFY(!calculator.HasCommitted());
        QVERIFY(!calculator.HistoryPrevious());
        calculator.SetInput("x");
        QVERIFY(!calculator.Message().isEmpty());

        // A file from a later version is left alone rather than half read.
        calculator.RestoreState(QJsonObject{{"version", 2}, {"radix", 16}});
        QCOMPARE(calculator.Radix(), 10);
    }

    void StateFileSavesAndLoads()
    {
        QTemporaryDir directory;
        const QString path = directory.path() + "/progcalc/state.json";
        {
            Calculator calculator;
            StateFile stateFile(calculator, path);
            calculator.SetInput("x = 5");
            calculator.Commit();
            calculator.SetRadix(2);
            // Not yet written: changes wait a moment, and are written when the file goes away.
            QVERIFY(!QFile::exists(path));
        }
        QVERIFY(QFile::exists(path));

        Calculator calculator;
        StateFile stateFile(calculator, path);
        QCOMPARE(calculator.Radix(), 2);
        calculator.SetInput("x");
        QCOMPARE(calculator.Dec(), QString("5"));
    }

    void UnreadableStateFileIsSetAside()
    {
        QTemporaryDir directory;
        const QString path = directory.path() + "/state.json";
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ not json");
        file.close();

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("isn't valid state"));
        Calculator calculator;
        StateFile stateFile(calculator, path);
        QCOMPARE(calculator.Radix(), 10);
        QVERIFY(!QFile::exists(path));
        const QStringList aside = QDir(directory.path()).entryList({"state.json.unreadable-*"});
        QCOMPARE(aside.size(), 1);
    }

    void ThemeReadsOmarchyColors()
    {
        QTemporaryDir directory;
        QVERIFY(QDir().mkpath(directory.path() + "/theme"));
        QFile colors(directory.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write(
            "accent = \"#81a1c1\"\nbackground = #2e3440 # Nord\nforeground = '#d8dee9'\ncolor1 = \"#bf616a\"\n");
        colors.close();

        Theme theme(nullptr, directory.path(), {}, {}, false);
        QCOMPARE(theme.Accent(), QColor("#81a1c1"));
        QCOMPARE(theme.Background(), QColor("#2e3440"));
        QCOMPARE(theme.Foreground(), QColor("#d8dee9"));
        // color1 stands in for red in older themes.
        QCOMPARE(theme.Red(), QColor("#bf616a"));
        QVERIFY(!theme.Light());
    }

    void ThemeWithoutOmarchyUsesTheBuiltInPalette()
    {
        QTemporaryDir directory;
        Theme theme(nullptr, directory.path(), {}, {}, false);
        QVERIFY(!theme.Light());
        QCOMPARE(theme.Accent(), QColor("#e95420"));
        QCOMPARE(theme.Radius(), 0);
        QCOMPARE(theme.TextScale(), 1.0);
    }

    void ThemeFollowsUbuntusAccent()
    {
        QCOMPARE(Theme::YaruAccent("Yaru"), QColor("#e95420"));
        QCOMPARE(Theme::YaruAccent("Yaru-dark"), QColor("#e95420"));
        QCOMPARE(Theme::YaruAccent("Yaru-blue"), QColor("#0073e5"));
        QCOMPARE(Theme::YaruAccent("Yaru-prussiangreen-dark"), QColor("#308280"));
        QVERIFY(!Theme::YaruAccent("Adwaita-dark").isValid());
        QVERIFY(!Theme::YaruAccent("Yaru-nonesuch").isValid());

        // Without Omarchy, the accent follows GNOME's theme as it changes.
        QTemporaryDir directory;
        Theme theme(nullptr, directory.path(), {}, {}, false);
        const auto setting = [&theme](const char *group, const char *key, const QVariant &value) {
            QMetaObject::invokeMethod(&theme, "OnSettingChanged", Q_ARG(QString, group), Q_ARG(QString, key),
                                      Q_ARG(QDBusVariant, QDBusVariant(value)));
        };
        setting("org.gnome.desktop.interface", "gtk-theme", "Yaru-purple-dark");
        QCOMPARE(theme.Accent(), QColor("#7764d8"));
        setting("org.gnome.desktop.interface", "gtk-theme", "Adwaita");
        QCOMPARE(theme.Accent(), QColor("#e95420"));

        // Omarchy's theme keeps its own.
        QTemporaryDir omarchy;
        QVERIFY(QDir().mkpath(omarchy.path() + "/theme"));
        QFile colors(omarchy.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("accent = \"#81a1c1\"\nbackground = \"#2e3440\"\n");
        colors.close();
        Theme themed(nullptr, omarchy.path(), {}, {}, false);
        QMetaObject::invokeMethod(&themed, "OnSettingChanged", Q_ARG(QString, "org.gnome.desktop.interface"),
                                  Q_ARG(QString, "gtk-theme"), Q_ARG(QDBusVariant, QDBusVariant("Yaru-red")));
        QCOMPARE(themed.Accent(), QColor("#81a1c1"));
    }

    void ThemeSwitchesToAChosenTheme()
    {
        QTemporaryDir directory;
        const QString userThemes = directory.path() + "/data/progcalc/themes";
        const auto write = [](const QString &path, const QByteArray &text) {
            QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(text);
        };
        const auto setting = [](Theme &theme, const char *group, const char *key, const QVariant &value) {
            QMetaObject::invokeMethod(&theme, "OnSettingChanged", Q_ARG(QString, group), Q_ARG(QString, key),
                                      Q_ARG(QDBusVariant, QDBusVariant(value)));
        };

        // System by default: the built-in palette and Ubuntu's accent, without Omarchy.
        Theme theme(nullptr, directory.path() + "/omarchy", {}, {}, false, userThemes);
        setting(theme, "org.gnome.desktop.interface", "gtk-theme", "Yaru-blue-dark");
        QVERIFY(theme.Selected().isEmpty());
        QCOMPARE(theme.Name(), QString("System"));
        QCOMPARE(theme.Accent(), QColor("#0073e5"));
        QCOMPARE(theme.Mode(), QColor("#0073e5"));

        // A built-in theme, chosen by its file name, takes the place of all of it.
        QVERIFY(theme.Themes().contains("tomorrow-night"));
        theme.SetSelected("tomorrow-night");
        QCOMPARE(theme.Selected(), QString("tomorrow-night"));
        QCOMPARE(theme.Name(), QString("Tomorrow Night"));
        QCOMPARE(theme.Accent(), QColor("#81a2be"));
        QCOMPARE(theme.Background(), QColor("#1d1f21"));
        QVERIFY(!theme.Light());
        // The top bar's chosen options are in its orange; System, without one, keeps the accent.
        QCOMPARE(theme.Mode(), QColor("#de935f"));
        // Its mode says dark, whatever the desktop prefers.
        setting(theme, "org.freedesktop.appearance", "color-scheme", 0u);
        QVERIFY(!theme.Light());

        // Stepping runs through the themes in the order of their names, System first, and wraps.
        const QStringList themes = theme.Themes();
        QCOMPARE(theme.Neighbour(1), themes.value(themes.indexOf("tomorrow-night") + 1));
        theme.SetSelected("");
        QCOMPARE(theme.Neighbour(1), themes.first());
        QCOMPARE(theme.Neighbour(-1), themes.last());

        // A user's theme made while progcalc runs is taken up, and one of a built-in theme's name
        // takes its place.
        write(userThemes + "/mine.toml", "name = \"Mine\"\naccent = \"#a3be8c\"\nbackground = \"#fafafa\"\n");
        QTRY_VERIFY(theme.Themes().contains("mine"));
        theme.SetSelected("mine");
        QCOMPARE(theme.Name(), QString("Mine"));
        QCOMPARE(theme.Accent(), QColor("#a3be8c"));
        QVERIFY(theme.Light());
        write(userThemes + "/tomorrow-night.toml", "name = \"My Night\"\naccent = \"#bf616a\"\nmode = \"dark\"\n");
        QTRY_VERIFY(theme.Themes().count("tomorrow-night") == 1 && theme.Themes().size() == themes.size() + 1);
        theme.SetSelected("tomorrow-night");
        QCOMPARE(theme.Name(), QString("My Night"));
        QCOMPARE(theme.Accent(), QColor("#bf616a"));

        // A theme that isn't there is System until it turns up.
        theme.SetSelected("later");
        QVERIFY(theme.Selected().isEmpty());
        QCOMPARE(theme.Accent(), QColor("#0073e5"));
        write(userThemes + "/later.toml", "accent = \"#123456\"\n");
        QTRY_COMPARE(theme.Selected(), QString("later"));
        QCOMPARE(theme.Name(), QString("later"));

        // A chosen theme wins over Omarchy's too.
        write(directory.path() + "/omarchy/theme/colors.toml", "accent = \"#81a1c1\"\nbackground = \"#2e3440\"\n");
        Theme themed(nullptr, directory.path() + "/omarchy", {}, {}, false, userThemes);
        QCOMPARE(themed.Accent(), QColor("#81a1c1"));
        themed.SetSelected("tomorrow-day");
        QCOMPARE(themed.Accent(), QColor("#4271ae"));
        QVERIFY(themed.Light());
    }

    void ThemeChoiceIsKeptAndSteppedFromTheWindow()
    {
        QTemporaryDir directory;
        Theme theme(nullptr, directory.path(), {}, {}, false, directory.path() + "/none");
        Calculator calculator;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("calculator", &calculator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.load(QUrl("qrc:/Progcalc/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        const QStringList themes = theme.Themes();
        QTest::keyClick(window, Qt::Key_T, Qt::AltModifier);
        QCOMPARE(calculator.ColorTheme(), themes.first());
        QCOMPARE(theme.Selected(), themes.first());
        auto *notice = window->findChild<QQuickItem *>("themeNotice");
        QVERIFY(notice);
        QTRY_VERIFY(notice->isVisible());
        QTest::keyClick(window, Qt::Key_T, Qt::AltModifier | Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_T, Qt::AltModifier | Qt::ShiftModifier);
        QCOMPARE(calculator.ColorTheme(), themes.last());
        QTRY_VERIFY(!notice->isVisible());

        // Kept with the state, and taken up again when it's read.
        Calculator restored;
        restored.RestoreState(calculator.SaveState());
        QCOMPARE(restored.ColorTheme(), themes.last());
    }
    void BuiltInThemesAreRead()
    {
        const QStringList keys{"accent",  "background", "foreground", "red",       "green",     "blue",
                               "yellow",  "magenta",    "cyan",       "muted",     "selection", "orange",
                               "top_bar", "set_bits",   "operators",  "variables", "negative",  "active_base"};
        const QStringList files = QDir(":/themes").entryList({"*.toml"});
        QVERIFY(files.contains("tomorrow-night.toml"));
        QVERIFY(files.contains("nord.toml"));
        for (const QString &file : files)
        {
            const QString path = ":/themes/" + file;
            const Theme::Palette palette = Theme::ReadThemeColors(path);
            for (const QString &key : keys)
            {
                QVERIFY2(palette.colors.contains(key), qPrintable(path + " lacks " + key));
            }
            QVERIFY2(palette.hasMode, qPrintable(path));
            QVERIFY2(!palette.name.isEmpty(), qPrintable(path));
            // Dimmed text stays between the text and the background: secondary, then faint.
            Theme theme(nullptr, QDir::tempPath() + "/progcalc-no-omarchy", {}, {}, false, "/nonexistent");
            theme.SetSelected(QFileInfo(file).completeBaseName());
            QCOMPARE(theme.Name(), palette.name);
            const auto distance = [&theme](const QColor &color) {
                return std::abs(color.lightness() - theme.Background().lightness());
            };
            QVERIFY2(distance(theme.Muted()) > distance(theme.Faint()), qPrintable(path));
            QVERIFY2(distance(theme.Foreground()) > distance(theme.Muted()), qPrintable(path));
        }
    }
    void ThemeTakesBordersDimmedTextAndSelectionFromTheTheme()
    {
        QTemporaryDir directory;
        QVERIFY(QDir().mkpath(directory.path() + "/theme"));
        const auto write = [&directory](const QByteArray &text) {
            QFile colors(directory.path() + "/theme/colors.toml");
            QVERIFY(colors.open(QIODevice::WriteOnly));
            colors.write(text);
        };

        write("background = \"#2e3440\"\nforeground = \"#d8dee9\"\nmuted = \"#4c566a\"\n"
              "light_foreground = \"#adb5c4\"\ndark_foreground = \"#667080\"\nselection = \"#434c5e\"\n");
        {
            Theme theme(nullptr, directory.path(), {}, {}, false);
            QCOMPARE(theme.Border(), QColor("#4c566a"));
            QCOMPARE(theme.Muted(), QColor("#adb5c4"));
            QCOMPARE(theme.Faint(), QColor("#667080"));
            QCOMPARE(theme.Selection(), QColor("#434c5e"));
        }

        // Without them, they're mixed; a light_foreground that is the foreground dims nothing, so
        // it's mixed too.
        write("accent = \"#808080\"\nbackground = \"#000000\"\nforeground = \"#ffffff\"\n"
              "light_foreground = \"#ffffff\"\n");
        Theme theme(nullptr, directory.path(), {}, {}, false);
        QVERIFY(theme.Muted() != theme.Foreground());
        QVERIFY(theme.Faint().lightness() < theme.Muted().lightness());
        QVERIFY(theme.Border().lightness() < theme.Faint().lightness());
        QCOMPARE(theme.Selection().alphaF(), 0.4f);
    }

    void ThemeRolesFallBackToThePalette()
    {
        QTemporaryDir directory;
        QVERIFY(QDir().mkpath(directory.path() + "/theme"));
        QFile colors(directory.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("accent = \"#000001\"\nbackground = \"#202020\"\nred = \"#000002\"\ngreen = \"#000003\"\n"
                     "yellow = \"#000004\"\nmagenta = \"#000005\"\ncyan = \"#000006\"\n"
                     "operators = \"#000007\"\n");
        colors.close();

        Theme theme(nullptr, directory.path(), {}, {}, false);
        // Named by role, it's used; otherwise its palette color.
        QCOMPARE(theme.Operators(), QColor("#000007"));
        QCOMPARE(theme.SetBits(), QColor("#000006"));
        QCOMPARE(theme.Variables(), QColor("#000004"));
        QCOMPARE(theme.Negative(), QColor("#000002"));
        QCOMPARE(theme.ActiveBase(), QColor("#000003"));
        // Without orange, the top bar takes the accent.
        QCOMPARE(theme.Mode(), QColor("#000001"));
    }

    void NegativeResults()
    {
        Calculator calculator;
        calculator.SetInput("0xFFFFFFFF");
        QVERIFY(!calculator.Negative());
        calculator.SetSigned(true);
        QVERIFY(calculator.Negative());
        calculator.SetInput("5");
        QVERIFY(!calculator.Negative());
        calculator.ToggleReal();
        calculator.SetInput("-0.5");
        QVERIFY(calculator.Negative());
        calculator.SetInput("0.5");
        QVERIFY(!calculator.Negative());
    }

    void ThemeDecidesLightFromTheBackground()
    {
        QTemporaryDir directory;
        QVERIFY(QDir().mkpath(directory.path() + "/theme"));
        QFile colors(directory.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("background = \"#fafafa\"\nforeground = \"#202020\"\n");
        colors.close();

        Theme theme(nullptr, directory.path(), {}, {}, false);
        QVERIFY(theme.Light());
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

        // The integer word is kept aside while real mode is on, and comes back after.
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

        // "1e20" is a float, as in C, where progcalc.el wants "1.0e20".
        calculator.SetInput("ans * 1e20 / 1e20 * 1.0e20");
        QCOMPARE(calculator.Message(), QString());
        QCOMPARE(calculator.Result(), QString("-1e+20"));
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
