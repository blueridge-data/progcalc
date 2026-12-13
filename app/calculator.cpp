#include "calculator.h"

#include "error.h"
#include "format.h"
#include "word.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QStringList>

namespace
{

constexpr int RADIXES[] = {16, 10, 8, 2};

QString FromStd(const std::string &text)
{
    return QString::fromStdString(text);
}

} // namespace

Calculator::Calculator(QObject *parent) : QObject(parent)
{
    Update();
}

QString Calculator::Input() const
{
    return input_;
}

void Calculator::SetInput(const QString &input)
{
    if (input == input_)
    {
        return;
    }
    input_ = input;
    emit InputChanged();
    Update();
}

int Calculator::Radix() const
{
    return radix_;
}

void Calculator::SetRadix(int radix)
{
    if (radix == radix_)
    {
        return;
    }
    // The numbers already typed keep their values: they are rewritten in the new base. An entry
    // that can't be read stays as it is, to be read in the new base.
    if (const auto converted = progcalc::ConvertEntry(input_.toStdString(), radix_, radix))
    {
        const QString text = FromStd(*converted);
        if (text != input_)
        {
            input_ = text;
            emit InputChanged();
        }
    }
    radix_ = radix;
    emit ModeChanged();
    Update();
}

int Calculator::Bits() const
{
    return bits_;
}

void Calculator::SetBits(int bits)
{
    if (bits == bits_ || real_)
    {
        return;
    }
    bits_ = bits;
    ans_ = progcalc::ToInteger(ans_, bits_);
    emit ModeChanged();
    Update();
}

bool Calculator::IsSigned() const
{
    return isSigned_;
}

void Calculator::SetSigned(bool isSigned)
{
    if (isSigned == isSigned_)
    {
        return;
    }
    isSigned_ = isSigned;
    emit ModeChanged();
    Update();
}

bool Calculator::Real() const
{
    return real_;
}

QString Calculator::Result() const
{
    return CopyText();
}

QString Calculator::Message() const
{
    return message_;
}

QString Calculator::AssignedName() const
{
    return assignedName_;
}

QString Calculator::Flags() const
{
    QStringList flags;
    if (flags_.overflow)
    {
        flags << "overflow";
    }
    if (flags_.truncated)
    {
        flags << "truncated";
    }
    return flags.join("   ");
}

QString Calculator::Hex() const
{
    return FromStd(progcalc::HexPanel(shown_, bits_));
}

QString Calculator::Dec() const
{
    return FromStd(progcalc::DecPanel(shown_, bits_, isSigned_));
}

QString Calculator::DecNote() const
{
    return FromStd(progcalc::DecUnsignedNote(shown_, bits_, isSigned_));
}

QString Calculator::Oct() const
{
    return FromStd(progcalc::OctPanel(shown_));
}

QString Calculator::Bin() const
{
    return FromStd(progcalc::BinPanel(shown_));
}

QString Calculator::F64() const
{
    return real_ ? FromStd(progcalc::FormatDouble(progcalc::DoubleOf(shown_))) : QString();
}

QString Calculator::F64Fields() const
{
    return real_ ? FromStd(progcalc::DoubleFields(shown_)) : QString();
}

bool Calculator::HasCommitted() const
{
    return hasCommitted_;
}

void Calculator::Commit()
{
    if (input_.trimmed().isEmpty() || !message_.isEmpty())
    {
        return;
    }
    if (!assignedName_.isEmpty())
    {
        variables_[assignedName_.toStdString()] = value_;
    }
    ans_ = value_;
    hasCommitted_ = true;
    lastExpression_ = input_.trimmed();
    SetInput("");
}

void Calculator::Clear()
{
    if (input_.isEmpty())
    {
        ans_ = uint64_t{0};
        hasCommitted_ = false;
        lastExpression_.clear();
        Update();
        return;
    }
    SetInput("");
}

void Calculator::CycleRadix(int step)
{
    int index = 0;
    for (int i = 0; i < 4; ++i)
    {
        if (RADIXES[i] == radix_)
        {
            index = i;
        }
    }
    SetRadix(RADIXES[((index + step) % 4 + 4) % 4]);
}

void Calculator::CycleBits()
{
    SetBits(bits_ == 64 ? 8 : bits_ * 2);
}

void Calculator::ToggleReal()
{
    const progcalc::Value shown = DisplayValue(shown_);
    if (real_)
    {
        bits_ = integerBits_;
        real_ = false;
    }
    else
    {
        integerBits_ = bits_;
        bits_ = 64;
        real_ = true;
    }
    ans_ = Convert(ans_);
    shown_ = DisplayBits(shown);
    emit ModeChanged();
    Update();
}

QString Calculator::AnsEntryForm() const
{
    if (const auto *real = std::get_if<double>(&ans_))
    {
        return FromStd(progcalc::RealEntryForm(*real));
    }
    return FromStd(progcalc::EntryForm(std::get<uint64_t>(ans_), radix_, bits_, isSigned_));
}

QString Calculator::CopyText() const
{
    if (real_)
    {
        return FromStd(progcalc::FormatDouble(progcalc::DoubleOf(shown_)));
    }
    return FromStd(progcalc::CopyForm(shown_, radix_, bits_, isSigned_));
}

void Calculator::CopyResult() const
{
    QGuiApplication::clipboard()->setText(CopyText());
}

int Calculator::WordBits() const
{
    return real_ ? integerBits_ : bits_;
}

progcalc::Value Calculator::Convert(const progcalc::Value &value) const
{
    if (real_)
    {
        return progcalc::ToReal(value, WordBits(), isSigned_);
    }
    return progcalc::ToInteger(value, bits_);
}

uint64_t Calculator::DisplayBits(const progcalc::Value &value) const
{
    if (real_)
    {
        return progcalc::DoubleDisplayBits(progcalc::ToReal(value, WordBits(), isSigned_));
    }
    return progcalc::ToInteger(value, bits_);
}

progcalc::Value Calculator::DisplayValue(uint64_t bits) const
{
    if (real_)
    {
        return progcalc::DoubleOf(bits);
    }
    return bits;
}

progcalc::Context Calculator::MakeContext() const
{
    progcalc::Context context;
    context.bits = WordBits();
    context.isSigned = isSigned_;
    context.radix = radix_;
    context.real = real_;
    context.variables = variables_;
    context.ans = ans_;
    return context;
}

void Calculator::Update()
{
    if (input_.trimmed().isEmpty())
    {
        value_ = ans_;
        shown_ = DisplayBits(ans_);
        message_.clear();
        assignedName_.clear();
        flags_ = {};
        emit DisplayChanged();
        return;
    }

    try
    {
        const progcalc::Evaluation evaluation = progcalc::Evaluate(input_.toStdString(), MakeContext());
        value_ = evaluation.value;
        shown_ = DisplayBits(evaluation.value);
        flags_ = evaluation.flags;
        assignedName_ = evaluation.assignedName ? FromStd(*evaluation.assignedName) : QString();
        message_.clear();
    }
    catch (const progcalc::Error &error)
    {
        // The panels keep the last valid result while the entry is mid-edit.
        message_ = FromStd(error.what());
        assignedName_.clear();
        flags_ = {};
    }
    emit DisplayChanged();
}

QString Calculator::BitString() const
{
    QString bits;
    for (int bit = bits_ - 1; bit >= 0; --bit)
    {
        bits += ((shown_ >> bit) & 1) != 0 ? '1' : '0';
    }
    return bits;
}

QString Calculator::CopyBase(int radix) const
{
    const QString text = radix == 0 ? FromStd(progcalc::FormatDouble(progcalc::DoubleOf(shown_)))
                                    : FromStd(progcalc::CopyForm(shown_, radix, bits_, isSigned_));
    QGuiApplication::clipboard()->setText(text);
    return text;
}

QString Calculator::LastExpression() const
{
    return lastExpression_;
}

void Calculator::FlipBit(int bit)
{
    if (bit < 0 || bit >= bits_)
    {
        return;
    }
    const uint64_t flipped = shown_ ^ (uint64_t{1} << bit);
    SetInput(real_ ? FromStd(progcalc::RealEntryForm(progcalc::DoubleOf(flipped)))
                   : FromStd(progcalc::EntryForm(flipped, radix_, bits_, isSigned_)));
}

QVariantMap Calculator::BitRange(int high, int low) const
{
    if (low < 0 || high < low || high >= bits_)
    {
        return {};
    }
    const int width = high - low + 1;
    const uint64_t field = progcalc::MaskToWidth(shown_ >> low, width);
    const uint64_t mask = progcalc::MaskToWidth(~uint64_t{0}, width) << low;
    const auto weight = uint64_t{1} << low;
    int ones = 0;
    for (uint64_t rest = field; rest != 0; rest &= rest - 1)
    {
        ++ones;
    }
    return {
        {"width", width},
        {"hex", FromStd(progcalc::CopyForm(field, 16, width, false))},
        {"dec", FromStd(progcalc::DecPanel(field, width, false))},
        // A one-bit field has no sign worth showing.
        {"signed", width > 1 ? FromStd(progcalc::DecPanel(field, width, true)) : QString()},
        {"oct", FromStd(progcalc::CopyForm(field, 8, width, false))},
        {"ones", ones},
        {"mask", FromStd(progcalc::HexPanel(mask, bits_))},
        {"weightDec", FromStd(progcalc::DecPanel(weight, 64, false))},
        {"weightHex", FromStd(progcalc::CopyForm(weight, 16, 64, false))},
        // The byte the lowest bit is in: which one, and what it holds.
        {"byte", low / 8},
        {"byteValue",
         QString("0x%1").arg((shown_ >> (low / 8 * 8)) & 0xFF, 2, 16, QChar('0')).toUpper().replace("0X", "0x")},
    };
}

void Calculator::ChangeBits(int high, int low, const QString &how)
{
    if (low < 0 || high < low || high >= bits_)
    {
        return;
    }
    const int width = high - low + 1;
    const uint64_t mask = progcalc::MaskToWidth(~uint64_t{0}, width) << low;
    if (how == "extract")
    {
        // A field is a plain number, in either mode.
        const uint64_t field = progcalc::MaskToWidth(shown_ >> low, width);
        SetInput(FromStd(progcalc::EntryForm(field, radix_, real_ ? 64 : bits_, real_ ? false : isSigned_)));
        return;
    }
    const uint64_t changed = how == "set"      ? shown_ | mask
                             : how == "clear"  ? shown_ & ~mask
                             : how == "invert" ? shown_ ^ mask
                                               : shown_;
    SetInput(real_ ? FromStd(progcalc::RealEntryForm(progcalc::DoubleOf(changed)))
                   : FromStd(progcalc::EntryForm(changed, radix_, bits_, isSigned_)));
}

void Calculator::Copy(const QString &text) const
{
    QGuiApplication::clipboard()->setText(text);
}
