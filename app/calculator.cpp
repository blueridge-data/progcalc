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
    SetInput("");
}

void Calculator::Clear()
{
    if (input_.isEmpty())
    {
        ans_ = uint64_t{0};
        hasCommitted_ = false;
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
