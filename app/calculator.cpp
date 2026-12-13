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
    if (bits == bits_)
    {
        return;
    }
    bits_ = bits;
    ans_ = progcalc::MaskToWidth(ans_, bits_);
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
        variables_[assignedName_.toStdString()] = shown_;
    }
    ans_ = shown_;
    hasCommitted_ = true;
    SetInput("");
}

void Calculator::Clear()
{
    if (input_.isEmpty())
    {
        ans_ = 0;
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

QString Calculator::AnsEntryForm() const
{
    return FromStd(progcalc::EntryForm(ans_, radix_, bits_, isSigned_));
}

QString Calculator::CopyText() const
{
    return FromStd(progcalc::CopyForm(shown_, radix_, bits_, isSigned_));
}

void Calculator::CopyResult() const
{
    QGuiApplication::clipboard()->setText(CopyText());
}

progcalc::Context Calculator::MakeContext() const
{
    progcalc::Context context;
    context.bits = bits_;
    context.isSigned = isSigned_;
    context.radix = radix_;
    context.variables = variables_;
    context.ans = ans_;
    return context;
}

void Calculator::Update()
{
    if (input_.trimmed().isEmpty())
    {
        shown_ = ans_;
        message_.clear();
        assignedName_.clear();
        flags_ = {};
        emit DisplayChanged();
        return;
    }

    try
    {
        const progcalc::Evaluation evaluation = progcalc::Evaluate(input_.toStdString(), MakeContext());
        shown_ = evaluation.value;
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
