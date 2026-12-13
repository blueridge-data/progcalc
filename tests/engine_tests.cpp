#include "error.h"
#include "evaluator.h"
#include "format.h"
#include "layout.h"
#include "tokenizer.h"
#include "word.h"

#include <QtTest>

#include <fstream>
#include <map>
#include <sstream>

using namespace progcalc;

namespace
{

// Where switching base deliberately writes an entry differently from progcalc.el (2026-12-13):
// a sign after another sign is unary, so it stays with its number, and two of the same sign keep
// a space between them rather than reading as C's "--" or "++". Keyed by from, to and entry.
const std::map<std::string, std::string> CONVERSION_DIFFERENCES = {
    {"10\t16\t- -5", "- -5"},  {"10\t10\t- -5", "- -5"},  {"10\t8\t- -5", "- -5"},  {"10\t2\t- -5", "- -101"},
    {"10\t16\t- - 5", "- -5"}, {"10\t10\t- - 5", "- -5"}, {"10\t8\t- - 5", "- -5"}, {"10\t2\t- - 5", "- -101"},
    {"10\t16\t+ +5", "+ +5"},  {"10\t10\t+ +5", "+ +5"},  {"10\t8\t+ +5", "+ +5"},  {"10\t2\t+ +5", "+ +101"},
    {"10\t16\t- +5", "-+5"},   {"10\t10\t- +5", "-+5"},   {"10\t8\t- +5", "-+5"},   {"10\t2\t- +5", "-+101"},
    {"10\t16\t~-5", "~-5"},    {"10\t10\t~-5", "~-5"},    {"10\t8\t~-5", "~-5"},    {"10\t2\t~-5", "~-101"},
};

} // namespace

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
        QTest::newRow("64-bit minimum") << quint64{0x8000'0000'0000'0000} << 64 << std::numeric_limits<qint64>::min();
    }

    void AsSigned()
    {
        QFETCH(quint64, value);
        QFETCH(int, bits);
        QFETCH(qint64, expected);
        QCOMPARE(progcalc::AsSigned(value, bits), expected);
    }

    void PanelsFormatLikeEmacs()
    {
        QCOMPARE(HexPanel(0xBE0, 32), std::string("0x0000_0BE0"));
        QCOMPARE(OctPanel(0xBE0), std::string("0o5_740"));
        QCOMPARE(BinPanel(0x5), std::string("0101"));
        QCOMPARE(DecPanel(1234567, 32, false), std::string("1,234,567"));
        // The most negative value negates without overflow.
        QCOMPARE(DecPanel(0x8000000000000000, 64, true), std::string("-9,223,372,036,854,775,808"));
        QCOMPARE(DecUnsignedNote(0xFF, 8, true), std::string("unsigned 255"));
        QCOMPARE(DecUnsignedNote(0x7F, 8, true), std::string());
        QCOMPARE(CopyForm(0xFF, 16, 32, false), std::string("0xFF"));
        QCOMPARE(CopyForm(0xFF, 10, 8, true), std::string("-1"));
        QCOMPARE(EntryForm(0xFF, 2, 8, false), std::string("11111111"));
    }

    void AssignmentNamesTheVariable()
    {
        const Evaluation evaluation = Evaluate("total = 2 + 3", Context{});
        QCOMPARE(evaluation.assignedName.value_or(""), std::string("total"));
        QCOMPARE(std::get<uint64_t>(evaluation.value), quint64{5});
        QVERIFY(!Evaluate("2 + 3", Context{}).assignedName);
    }

    // Every base switch generated from the Emacs progcalc.el by bin/reference. The one known
    // difference: Emacs integers have no size limit, so it rewrites literals wider than 64 bits;
    // the engine leaves such an entry as it is.
    void MatchesEmacsConversions()
    {
        std::ifstream file(CONVERSION_FILE);
        QVERIFY2(file, "tests/reference/conversion.tsv is missing: run bin/reference");

        int lines = 0;
        int mismatches = 0;
        std::string line;
        while (std::getline(file, line))
        {
            std::istringstream fields(line);
            std::string from, to, entry, expected;
            std::getline(fields, from, '\t');
            std::getline(fields, to, '\t');
            std::getline(fields, entry, '\t');
            std::getline(fields, expected);

            bool tooWide = false;
            try
            {
                for (const Token &token : Tokenize(entry, std::stoi(from)))
                {
                    // Floats are copied as typed, however wide the number they name.
                    tooWide = tooWide || (token.kind == TokenKind::Integer && token.exceeds64Bits);
                }
            }
            catch (const Error &)
            {
            }

            const std::optional<std::string> converted = ConvertEntry(entry, std::stoi(from), std::stoi(to));
            const std::string got = converted.value_or("nil");
            const auto difference = CONVERSION_DIFFERENCES.find(from + "\t" + to + "\t" + entry);
            const std::string want = tooWide                                      ? "nil"
                                     : difference != CONVERSION_DIFFERENCES.end() ? difference->second
                                                                                  : expected;

            ++lines;
            if (got != want)
            {
                ++mismatches;
                if (mismatches <= 40)
                {
                    qWarning().noquote() << QString::fromStdString(from + " -> " + to + "  " + entry + "  want " +
                                                                   want + "  got " + got);
                }
            }
        }

        QVERIFY(lines > 0);
        QCOMPARE(mismatches, 0);
    }

    // Every result generated from the Emacs progcalc.el by bin/reference, compared in one pass so
    // all the differences show at once.
    void MatchesEmacsReference()
    {
        CompareWithReference(REFERENCE_FILE, false);
    }

    void MatchesEmacsRealReference()
    {
        CompareWithReference(REAL_REFERENCE_FILE, true);
    }

    void RealValuesConvertForIntegerMode()
    {
        Flags flags;
        QCOMPARE(ToInteger(Value{2.5}, 32, &flags), quint64{2});
        QVERIFY(flags.truncated);
        QCOMPARE(ToInteger(Value{-1.0}, 8), quint64{0xFF});
        // Past 2^64, only the low bits of the exact integer are left: 2^70 has none of them.
        QCOMPARE(ToInteger(Value{1180591620717411303424.0}, 64), quint64{0});
        QCOMPARE(ToInteger(Value{std::nan("")}, 32), quint64{0});
        QCOMPARE(ToReal(Value{uint64_t{0xFF}}, 8, true), -1.0);
        QCOMPARE(ToReal(Value{uint64_t{0xFF}}, 8, false), 255.0);
    }

    void LayoutsReadTheirFields()
    {
        const std::vector<Field> fields = ParseLayout("  EN[0], MODE[1:3]\tCOUNT_2[15:8] ");
        QCOMPARE(fields.size(), size_t{3});
        QCOMPARE(QString::fromStdString(fields[1].name), QString("MODE"));
        // [lo:hi] reads as [hi:lo].
        QCOMPARE(fields[1].high, 3);
        QCOMPARE(fields[1].low, 1);
        QCOMPARE(fields[0].high, 0);
        QCOMPARE(fields[2].low, 8);
        QCOMPARE(ParseLayout("TOP[63]")[0].high, 63);
    }

    void LayoutsRejectWhatTheyCantRead_data()
    {
        QTest::addColumn<QString>("spec");
        QTest::addColumn<QString>("message");
        QTest::newRow("empty") << "  " << "No fields yet";
        QTest::newRow("junk") << "EN[0] oops" << "Can't read 'oops'";
        QTest::newRow("no name") << "[3]" << "Can't read '[3]'";
        QTest::newRow("unclosed") << "MODE[3:1" << "Can't read 'MODE[3:1'";
        QTest::newRow("trailing") << "MODE[3:1]x" << "Can't read 'MODE[3:1]x'";
        QTest::newRow("no low") << "MODE[3:]" << "Can't read 'MODE[3:]'";
        QTest::newRow("past 63") << "A[64]" << "Bit 64 in 'A[64]' is past bit 63";
        QTest::newRow("long") << "A[0063]" << "Bit 0063 in 'A[0063]' is past bit 63";
        QTest::newRow("overlap") << "A[3:0] B[7:3]" << "'B[7:3]' overlaps A";
        QTest::newRow("inside") << "A[7:0] B[4]" << "'B[4]' overlaps A";
        QTest::newRow("twice") << "A[0] A[1]" << "Two fields are called 'A'";
    }

    void LayoutsRejectWhatTheyCantRead()
    {
        QFETCH(QString, spec);
        QFETCH(QString, message);
        try
        {
            ParseLayout(spec.toStdString());
            QFAIL("read without an error");
        }
        catch (const Error &error)
        {
            QVERIFY2(QString(error.what()).startsWith(message), error.what());
        }
    }

    void BuiltInLayoutsRead()
    {
        for (const Layout &layout : BuiltInLayouts())
        {
            QVERIFY2(!ParseLayout(layout.spec).empty(), layout.name.c_str());
        }
    }

  private:
    // Reads lines of base, bits, u or s, expression, then the expected value (and flags, in
    // integer mode), and evaluates each with the variables generate.el uses.
    void CompareWithReference(const char *path, bool real)
    {
        std::ifstream file(path);
        QVERIFY2(file, "A reference file in tests/reference is missing: run bin/reference");

        int lines = 0;
        int mismatches = 0;
        std::string line;
        while (std::getline(file, line))
        {
            std::istringstream fields(line);
            std::string radix, bits, sign, expression, expected, flags;
            std::getline(fields, radix, '\t');
            std::getline(fields, bits, '\t');
            std::getline(fields, sign, '\t');
            std::getline(fields, expression, '\t');
            std::getline(fields, expected, '\t');
            std::getline(fields, flags);

            Context context;
            context.radix = std::stoi(radix);
            context.bits = std::stoi(bits);
            context.isSigned = sign == "s";
            context.real = real;
            context.variables = {
                {"mask", uint64_t{0xFF00}}, {"x", uint64_t{5}}, {"r", 2.5}, {"neg", -2.5}, {"big", 1e30},
            };
            context.ans = uint64_t{42};
            context.pin = 0x1234;

            const std::string want = expected == "error" || real ? expected : expected + " " + flags;
            std::string got;
            try
            {
                const Evaluation evaluation = Evaluate(expression, context);
                got = real ? FormatDouble(std::get<double>(evaluation.value))
                           : QString::number(std::get<uint64_t>(evaluation.value), 16).toUpper().toStdString() + " " +
                                 FlagsText(evaluation.flags);
            }
            catch (const Error &)
            {
                got = "error";
            }

            ++lines;
            if (got != want)
            {
                ++mismatches;
                if (mismatches <= 40)
                {
                    qWarning().noquote() << QString::fromStdString(radix + " " + bits + sign + "  " + expression +
                                                                   "  want " + want + "  got " + got);
                }
            }
        }

        QVERIFY(lines > 0);
        QCOMPARE(mismatches, 0);
    }

    static std::string FlagsText(const Flags &flags)
    {
        if (flags.overflow && flags.truncated)
        {
            return "overflow,truncated";
        }
        if (flags.overflow)
        {
            return "overflow";
        }
        return flags.truncated ? "truncated" : "-";
    }
};

QTEST_APPLESS_MAIN(EngineTests)
#include "engine_tests.moc"
