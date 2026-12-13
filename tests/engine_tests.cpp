#include "word.h"

#include <QtTest>

using namespace progcalc;

class EngineTests : public QObject
{
    Q_OBJECT

  private slots:
    void MaskToWidth_data()
    {
        QTest::addColumn<quint64>("value");
        QTest::addColumn<int>("bits");
        QTest::addColumn<quint64>("expected");

        QTest::newRow("8-bit") << quint64{0x1234} << 8 << quint64{0x34};
        QTest::newRow("16-bit") << quint64{0x12345678} << 16 << quint64{0x5678};
        QTest::newRow("32-bit") << quint64{0x1122334455667788} << 32 << quint64{0x55667788};
        QTest::newRow("64-bit keeps everything") << ~quint64{0} << 64 << ~quint64{0};
    }

    void MaskToWidth()
    {
        QFETCH(quint64, value);
        QFETCH(int, bits);
        QFETCH(quint64, expected);
        QCOMPARE(progcalc::MaskToWidth(value, bits), expected);
    }

    void AsSigned_data()
    {
        QTest::addColumn<quint64>("value");
        QTest::addColumn<int>("bits");
        QTest::addColumn<qint64>("expected");

        QTest::newRow("8-bit positive") << quint64{0x7F} << 8 << qint64{127};
        QTest::newRow("8-bit negative") << quint64{0x80} << 8 << qint64{-128};
        QTest::newRow("8-bit minus one") << quint64{0xFF} << 8 << qint64{-1};
        QTest::newRow("32-bit ignores upper bits") << quint64{0xABCD'FFFF'FFFE} << 32 << qint64{-2};
        QTest::newRow("64-bit minimum") << quint64{0x8000'0000'0000'0000} << 64
                                        << std::numeric_limits<qint64>::min();
    }

    void AsSigned()
    {
        QFETCH(quint64, value);
        QFETCH(int, bits);
        QFETCH(qint64, expected);
        QCOMPARE(progcalc::AsSigned(value, bits), expected);
    }
};

QTEST_APPLESS_MAIN(EngineTests)
#include "engine_tests.moc"
