#include "calculator.h"

#include "error.h"
#include "format.h"
#include "ieee754.h"
#include "word.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QStringList>

#include <algorithm>
#include <iterator>
#include <optional>

namespace
{

constexpr int RADIXES[] = {16, 10, 8, 2};

// The set bits of value, highest first, runs as hi:lo: 0b11010001 gives "7:6 4 0".
QString BitRanges(uint64_t value)
{
    QStringList ranges;
    for (int bit = 63; bit >= 0; --bit)
    {
        if (((value >> bit) & 1) == 0)
        {
            continue;
        }
        const int high = bit;
        while (bit > 0 && ((value >> (bit - 1)) & 1) != 0)
        {
            --bit;
        }
        ranges.append(high == bit ? QString::number(bit) : QString("%1:%2").arg(high).arg(bit));
    }
    return ranges.join(' ');
}

// The layout real mode shows its double with.
constexpr const char *REAL_LAYOUT = "IEEE double";
constexpr const char *SINGLE_LAYOUT = "IEEE float";

QString FromStd(const std::string &text)
{
    return QString::fromStdString(text);
}

// The version of SaveState's layout, to read older files differently if it ever changes.
constexpr int STATE_VERSION = 1;

// A value as JSON. Both kinds are kept as their exact bits in hex, since JSON numbers can't hold
// every 64-bit integer, NaN or infinity.
QJsonObject ValueToJson(const progcalc::Value &value)
{
    if (const auto *real = std::get_if<double>(&value))
    {
        return {{"real", QString::number(progcalc::DoubleBits(*real), 16)}};
    }
    return {{"integer", QString::number(std::get<uint64_t>(value), 16)}};
}

std::optional<progcalc::Value> ValueFromJson(const QJsonValue &json)
{
    const QJsonObject object = json.toObject();
    bool ok = false;
    if (object.value("real").isString())
    {
        const uint64_t bits = object.value("real").toString().toULongLong(&ok, 16);
        return ok ? std::optional<progcalc::Value>(progcalc::DoubleOf(bits)) : std::nullopt;
    }
    if (object.value("integer").isString())
    {
        const uint64_t integer = object.value("integer").toString().toULongLong(&ok, 16);
        return ok ? std::optional<progcalc::Value>(integer) : std::nullopt;
    }
    return std::nullopt;
}

bool IsRadix(int radix)
{
    return std::find(std::begin(RADIXES), std::end(RADIXES), radix) != std::end(RADIXES);
}

bool IsWordSize(int bits)
{
    return std::find(std::begin(progcalc::WORD_SIZES), std::end(progcalc::WORD_SIZES), bits) !=
           std::end(progcalc::WORD_SIZES);
}

} // namespace

Calculator::Calculator(QObject *parent) : QObject(parent)
{
    connect(this, &Calculator::ModeChanged, this, &Calculator::StateChanged);
    // The lists are written in the current base and word.
    connect(this, &Calculator::ModeChanged, this, &Calculator::ListsChanged);
    Update();
}

QString Calculator::Input() const
{
    return input_;
}

void Calculator::SetInput(const QString &input)
{
    // Typing, or anything else that sets the entry, leaves the history.
    historyIndex_ = -1;
    ReplaceInput(input);
}

void Calculator::ReplaceInput(const QString &input)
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
    // In real mode, 32 for floats and 64 for doubles. The value shown is read again as the new
    // size has it: a double's nearest float, or a float's exact double.
    if (real_)
    {
        if (bits != 32 && bits != 64)
        {
            return;
        }
        const progcalc::Value shown = DisplayValue(shown_);
        realBits_ = bits;
        bits_ = bits;
        shown_ = DisplayBits(shown);
        emit ModeChanged();
        emit LayoutsChanged();
        Update();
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

bool Calculator::Negative() const
{
    if (real_)
    {
        return progcalc::RealOf(shown_, realBits_) < 0;
    }
    return isSigned_ && bits_ > 0 && ((shown_ >> (bits_ - 1)) & 1) != 0;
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
    return real_ ? FromStd(progcalc::FormatDouble(progcalc::RealOf(shown_, realBits_), realBits_)) : QString();
}

QString Calculator::F64Fields() const
{
    return real_ ? FromStd(progcalc::RealFields(shown_, realBits_)) : QString();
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
    // Recalling the newest entry and committing it again adds no new entry; its value is updated,
    // since an expression with ans or a variable in it can give a new one.
    if (!history_.isEmpty() && history_.last().expression == lastExpression_ && history_.last().radix == radix_)
    {
        history_.last().value = value_;
    }
    else
    {
        history_.append({lastExpression_, radix_, value_});
        while (history_.size() > HISTORY_MAX)
        {
            history_.removeFirst();
        }
    }
    SetInput("");
    emit ListsChanged();
    emit StateChanged();
}

void Calculator::Clear()
{
    if (input_.isEmpty())
    {
        ans_ = uint64_t{0};
        hasCommitted_ = false;
        lastExpression_.clear();
        Update();
        emit ListsChanged();
        emit StateChanged();
        return;
    }
    SetInput("");
}

bool Calculator::HistoryPrevious()
{
    if (history_.isEmpty() || historyIndex_ == 0)
    {
        return false;
    }
    if (historyIndex_ < 0)
    {
        historyDraft_ = input_;
        historyIndex_ = static_cast<int>(history_.size());
    }
    --historyIndex_;
    ShowHistoryEntry();
    return true;
}

bool Calculator::HistoryNext()
{
    if (historyIndex_ < 0)
    {
        return false;
    }
    if (++historyIndex_ < history_.size())
    {
        ShowHistoryEntry();
        return true;
    }
    historyIndex_ = -1;
    ReplaceInput(historyDraft_);
    return true;
}

void Calculator::ShowHistoryEntry()
{
    ReplaceInput(ExpressionInCurrentBase(history_.at(historyIndex_)));
}

QString Calculator::ExpressionInCurrentBase(const HistoryEntry &entry) const
{
    // An entry is written in the base it was typed in, which may not be the base now.
    if (entry.radix == radix_)
    {
        return entry.expression;
    }
    const auto converted = progcalc::ConvertEntry(entry.expression.toStdString(), entry.radix, radix_);
    return converted ? FromStd(*converted) : entry.expression;
}

QString Calculator::ShownForm(const progcalc::Value &value) const
{
    const uint64_t bits = DisplayBits(value);
    return real_ ? FromStd(progcalc::FormatDouble(progcalc::RealOf(bits, realBits_), realBits_))
                 : FromStd(progcalc::CopyForm(bits, radix_, bits_, isSigned_));
}

QString Calculator::TypedForm(const progcalc::Value &value) const
{
    const uint64_t bits = DisplayBits(value);
    return real_ ? FromStd(progcalc::RealEntryForm(progcalc::RealOf(bits, realBits_), realBits_))
                 : FromStd(progcalc::EntryForm(bits, radix_, bits_, isSigned_));
}

QVariantList Calculator::HistoryList() const
{
    QVariantList list;
    for (int index = static_cast<int>(history_.size()) - 1; index >= 0; --index)
    {
        const HistoryEntry &entry = history_.at(index);
        list.append(QVariantMap{
            {"index", index},
            {"expression", ExpressionInCurrentBase(entry)},
            {"result", ShownForm(entry.value)},
            {"entry", TypedForm(entry.value)},
        });
    }
    return list;
}

QVariantList Calculator::VariableList() const
{
    QVariantList list{QVariantMap{
        {"name", "ans"}, {"value", ShownForm(ans_)}, {"real", std::holds_alternative<double>(ans_)}, {"ans", true}}};
    // The map keeps them sorted by name.
    for (const auto &[name, value] : variables_)
    {
        list.append(QVariantMap{{"name", FromStd(name)},
                                {"value", ShownForm(value)},
                                {"real", std::holds_alternative<double>(value)},
                                {"ans", false}});
    }
    // After ans, which it is like: a value the calculator keeps, by a name it gives.
    if (pin_)
    {
        list.insert(1, QVariantMap{{"name", "pin"},
                                   {"value", ShownForm(*pin_)},
                                   {"real", std::holds_alternative<double>(*pin_)},
                                   {"ans", false},
                                   {"pin", true}});
    }
    return list;
}

void Calculator::RecallHistory(int index)
{
    if (index < 0 || index >= history_.size())
    {
        return;
    }
    // From here, ↑ and ↓ go on to the entries either side of it.
    if (historyIndex_ < 0)
    {
        historyDraft_ = input_;
    }
    historyIndex_ = index;
    ShowHistoryEntry();
}

void Calculator::ForgetVariable(const QString &name)
{
    // pin is listed with the variables; forgetting it unpins.
    if (name == "pin" && pin_)
    {
        Unpin();
        return;
    }
    const auto found = variables_.find(name.toStdString());
    if (found == variables_.end())
    {
        return;
    }
    variables_.erase(found);
    // The entry may name it, and now reads differently.
    Update();
    emit ListsChanged();
    emit StateChanged();
}

void Calculator::ForgetHistoryEntry(int index)
{
    if (index < 0 || index >= history_.size())
    {
        return;
    }
    history_.removeAt(index);
    // The indexes past it have moved, so recalling starts again from the newest.
    historyIndex_ = -1;
    emit ListsChanged();
    emit StateChanged();
}

void Calculator::ClearHistory()
{
    if (history_.isEmpty())
    {
        return;
    }
    history_.clear();
    historyIndex_ = -1;
    emit ListsChanged();
    emit StateChanged();
}

const progcalc::Layout *Calculator::FindLayout(const QString &name) const
{
    const std::string wanted = name.toStdString();
    for (const auto *layouts : {&progcalc::BuiltInLayouts(), &savedLayouts_})
    {
        for (const progcalc::Layout &layout : *layouts)
        {
            if (layout.name == wanted)
            {
                return &layout;
            }
        }
    }
    return nullptr;
}

std::vector<progcalc::Field> Calculator::ShownFields() const
{
    const progcalc::Layout *layout = FindLayout(LayoutName());
    if (layout == nullptr)
    {
        return {};
    }
    std::vector<progcalc::Field> fields;
    try
    {
        fields = progcalc::ParseLayout(layout->spec);
    }
    catch (const progcalc::Error &)
    {
        // Saved layouts are checked before they are kept, so this is never expected.
        return {};
    }
    // Top first, as the bit pad reads, so that neighbouring fields take turns with the colors.
    std::sort(fields.begin(), fields.end(),
              [](const progcalc::Field &a, const progcalc::Field &b) { return a.high > b.high; });
    // A field above the word isn't there; one across its top is cut to it.
    fields.erase(std::remove_if(fields.begin(), fields.end(),
                                [this](const progcalc::Field &field) { return field.low >= bits_; }),
                 fields.end());
    return fields;
}

QVariantList Calculator::LayoutList() const
{
    QVariantList list;
    for (const auto *layouts : {&progcalc::BuiltInLayouts(), &savedLayouts_})
    {
        for (const progcalc::Layout &layout : *layouts)
        {
            list.append(QVariantMap{{"name", FromStd(layout.name)},
                                    {"spec", FromStd(layout.spec)},
                                    {"builtIn", layouts == &progcalc::BuiltInLayouts()}});
        }
    }
    return list;
}

QString Calculator::LayoutName() const
{
    if (real_)
    {
        return realBits_ == 32 ? SINGLE_LAYOUT : REAL_LAYOUT;
    }
    return layoutName_;
}

void Calculator::SetLayoutName(const QString &name)
{
    const QString picked = FindLayout(name) != nullptr ? name : QString();
    if (picked == layoutName_)
    {
        return;
    }
    layoutName_ = picked;
    emit LayoutsChanged();
    emit DisplayChanged();
    emit StateChanged();
}

QString Calculator::ColorTheme() const
{
    return colorTheme_;
}

void Calculator::SetColorTheme(const QString &theme)
{
    if (theme == colorTheme_)
    {
        return;
    }
    colorTheme_ = theme;
    emit ColorThemeChanged();
    emit StateChanged();
}

QVariantMap Calculator::ViewOf(const std::vector<progcalc::Field> &fields, size_t i, uint64_t bits, int wordBits)
{
    const progcalc::Field &field = fields[i];
    if (field.view.kind == progcalc::View::Kind::None)
    {
        return {{"view", QString()}, {"local", QString()}, {"viewError", QString()}};
    }
    // Each field's value, for an expression to use by name; those above the word are cut off, as
    // their chips are.
    const auto valueOf = [&](const progcalc::Field &each) {
        const int high = std::min(each.high, wordBits - 1);
        return each.low > high ? uint64_t{0} : progcalc::MaskToWidth(bits >> each.low, high - each.low + 1);
    };
    std::map<std::string, uint64_t, std::less<>> values;
    for (const progcalc::Field &each : fields)
    {
        values[each.name] = valueOf(each);
    }
    try
    {
        const progcalc::ViewText text = progcalc::FormatView(field, valueOf(field), values);
        return {{"view", FromStd(text.text)}, {"local", FromStd(text.local)}, {"viewError", QString()}};
    }
    catch (const progcalc::Error &error)
    {
        return {{"view", QString("?")}, {"local", QString()}, {"viewError", FromStd(error.what())}};
    }
}

QVariantList Calculator::FieldList() const
{
    QVariantList list;
    const std::vector<progcalc::Field> fields = ShownFields();
    for (size_t i = 0; i < fields.size(); ++i)
    {
        const progcalc::Field &field = fields[i];
        const int high = std::min(field.high, bits_ - 1);
        const int width = high - field.low + 1;
        const uint64_t value = progcalc::MaskToWidth(shown_ >> field.low, width);
        list.append(QVariantMap{
            {"name", FromStd(field.name)},
            {"high", high},
            {"low", field.low},
            {"width", width},
            {"clipped", high != field.high},
            {"color", static_cast<int>(i % 4)},
            {"value", FromStd(progcalc::CopyForm(value, radix_, width, false))},
            {"dec", FromStd(progcalc::DecPanel(value, width, false))},
            // While something is pinned: the field's pinned value, and whether it differs.
            {"was", pin_ ? FromStd(progcalc::CopyForm(progcalc::MaskToWidth(PinBits() >> field.low, width), radix_,
                                                      width, false))
                         : QString()},
            {"changed", pin_ && progcalc::MaskToWidth((PinBits() ^ shown_) >> field.low, width) != 0},
        });
        // What its view makes of it, and of the pinned value.
        QVariantMap entry = list.last().toMap();
        entry.insert(ViewOf(fields, i, shown_, bits_));
        entry.insert("wasView", pin_ ? ViewOf(fields, i, PinBits(), bits_).value("view") : QVariant(QString()));
        // Whether the view's own form can be typed to set it.
        const auto kind = field.view.kind;
        entry.insert("typesView", kind != progcalc::View::Kind::None && kind != progcalc::View::Kind::Expression);
        list.last() = entry;
    }
    return list;
}

QVariantList Calculator::BitFields() const
{
    QVariantList owners;
    for (int bit = 0; bit < bits_; ++bit)
    {
        owners.append(-1);
    }
    const std::vector<progcalc::Field> fields = ShownFields();
    for (size_t i = 0; i < fields.size(); ++i)
    {
        for (int bit = fields[i].low; bit <= std::min(fields[i].high, bits_ - 1); ++bit)
        {
            owners[bit] = static_cast<int>(i);
        }
    }
    return owners;
}

QVariantMap Calculator::CheckLayout(const QString &name, const QString &spec, const QString &original) const
{
    const QString trimmed = name.trimmed();
    QString nameError;
    if (trimmed.isEmpty())
    {
        nameError = "Give it a name";
    }
    else if (const progcalc::Layout *same = FindLayout(trimmed); same != nullptr && trimmed != original)
    {
        const auto &builtIns = progcalc::BuiltInLayouts();
        const bool builtIn = same >= builtIns.data() && same < builtIns.data() + builtIns.size();
        nameError = builtIn ? "'" + trimmed + "' is built in; pick another name"
                            : "There is already a layout called '" + trimmed + "'";
    }

    QString specError;
    QVariantList fields;
    try
    {
        std::vector<progcalc::Field> parsed = progcalc::ParseLayout(spec.toStdString());
        std::sort(parsed.begin(), parsed.end(),
                  [](const progcalc::Field &a, const progcalc::Field &b) { return a.high > b.high; });
        for (size_t i = 0; i < parsed.size(); ++i)
        {
            QVariantMap field{{"name", FromStd(parsed[i].name)},
                              {"high", parsed[i].high},
                              {"low", parsed[i].low},
                              {"color", static_cast<int>(i % 4)}};
            // What its view makes of the shown value, so that a wrong one shows as it's written.
            field.insert(ViewOf(parsed, i, shown_, 64));
            fields.append(field);
        }
    }
    catch (const progcalc::Error &error)
    {
        specError = FromStd(error.what());
    }
    return {{"nameError", nameError}, {"specError", specError}, {"fields", fields}};
}

QString Calculator::SaveLayout(const QString &name, const QString &spec, const QString &original)
{
    const QVariantMap check = CheckLayout(name, spec, original);
    for (const char *error : {"nameError", "specError"})
    {
        if (!check.value(error).toString().isEmpty())
        {
            return check.value(error).toString();
        }
    }
    // Kept as typed, apart from the ends, so that it reads back as it was written.
    progcalc::Layout layout{name.trimmed().toStdString(), spec.simplified().toStdString()};
    const auto existing =
        std::find_if(savedLayouts_.begin(), savedLayouts_.end(), [&original](const progcalc::Layout &saved) {
            return !original.isEmpty() && saved.name == original.toStdString();
        });
    if (existing != savedLayouts_.end())
    {
        *existing = layout;
    }
    else
    {
        savedLayouts_.push_back(layout);
    }
    layoutName_ = name.trimmed();
    emit LayoutsChanged();
    emit DisplayChanged();
    emit StateChanged();
    return {};
}

void Calculator::DeleteLayout(const QString &name)
{
    const auto found = std::find_if(savedLayouts_.begin(), savedLayouts_.end(), [&name](const progcalc::Layout &saved) {
        return saved.name == name.toStdString();
    });
    if (found == savedLayouts_.end())
    {
        return;
    }
    savedLayouts_.erase(found);
    if (layoutName_ == name)
    {
        layoutName_.clear();
    }
    emit LayoutsChanged();
    emit DisplayChanged();
    emit StateChanged();
}

QString Calculator::SetField(int high, int low, const QString &text)
{
    if (low < 0 || high < low || high >= bits_)
    {
        return "Those bits aren't in the word";
    }
    if (text.trimmed().isEmpty())
    {
        return "Type a value";
    }
    // Written as the field's view shows it, if it has one and this is in its form.
    std::optional<uint64_t> viewed;
    for (const progcalc::Field &field : ShownFields())
    {
        if (field.low == low && std::min(field.high, bits_ - 1) == high)
        {
            viewed = progcalc::ParseViewValue(field, text.toStdString());
        }
    }
    // Else read in the whole 64-bit word, so that a value too wide for the run can be told apart.
    progcalc::Context context = MakeContext();
    context.bits = 64;
    context.isSigned = false;
    context.real = false;
    uint64_t value = 0;
    try
    {
        value = viewed ? *viewed : progcalc::ToInteger(progcalc::Evaluate(text.toStdString(), context).value, 64);
    }
    catch (const progcalc::Error &error)
    {
        return FromStd(error.what());
    }

    const int width = high - low + 1;
    const uint64_t largest = progcalc::MaskToWidth(~uint64_t{0}, width);
    const auto asSigned = static_cast<int64_t>(value);
    // As a negative number, it fits in the run's two's complement if its top bit is a sign bit.
    const bool fitsNegative = asSigned < 0 && width < 64 && asSigned >= -(int64_t{1} << (width - 1));
    if (value > largest && !fitsNegative)
    {
        return "'" + text.trimmed() + "' doesn't fit in " + QString::number(width) + " bits: the most is " +
               FromStd(progcalc::CopyForm(largest, radix_, width, false));
    }
    const uint64_t mask = largest << low;
    const uint64_t changed = (shown_ & ~mask) | ((value & largest) << low);
    SetInput(real_ ? FromStd(progcalc::RealEntryForm(progcalc::RealOf(changed, realBits_), realBits_))
                   : FromStd(progcalc::EntryForm(changed, radix_, bits_, isSigned_)));
    return {};
}

uint64_t Calculator::PinBits() const
{
    return pin_ ? DisplayBits(*pin_) : 0;
}

bool Calculator::Pinned() const
{
    return pin_.has_value();
}

QString Calculator::PinBitString() const
{
    if (!pin_)
    {
        return {};
    }
    const uint64_t pin = PinBits();
    QString bits;
    for (int bit = bits_ - 1; bit >= 0; --bit)
    {
        bits += ((pin >> bit) & 1) != 0 ? '1' : '0';
    }
    return bits;
}

QVariantMap Calculator::Compare() const
{
    if (!pin_)
    {
        return {};
    }
    const uint64_t pin = PinBits();
    const uint64_t difference = pin ^ shown_;
    int count = 0;
    for (uint64_t rest = difference; rest != 0; rest &= rest - 1)
    {
        ++count;
    }
    return {
        {"pin", FromStd(progcalc::HexPanel(pin, bits_))},
        {"value", ShownForm(*pin_)},
        {"label", pinLabel_},
        {"xor", FromStd(progcalc::HexPanel(difference, bits_))},
        {"count", count},
        {"differ", BitRanges(difference)},
        {"on", BitRanges(shown_ & ~pin)},
        {"off", BitRanges(pin & ~shown_)},
    };
}

void Calculator::SetPin(std::optional<progcalc::Value> pin, const QString &label)
{
    pin_ = std::move(pin);
    pinLabel_ = label;
    emit ListsChanged();
    // The entry may name pin, and now reads differently.
    Update();
}

void Calculator::TogglePin()
{
    if (pin_)
    {
        Unpin();
        return;
    }
    SetPin(DisplayValue(shown_), QString());
}

void Calculator::PinHistoryEntry(int index)
{
    if (index < 0 || index >= history_.size())
    {
        return;
    }
    const HistoryEntry &entry = history_[index];
    SetPin(entry.value, ExpressionInCurrentBase(entry));
}

void Calculator::Unpin()
{
    if (pin_)
    {
        SetPin(std::nullopt, QString());
    }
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
    if (real_)
    {
        SetBits(realBits_ == 64 ? 32 : 64);
        return;
    }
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
        bits_ = realBits_;
        real_ = true;
    }
    ans_ = Convert(ans_);
    shown_ = DisplayBits(shown);
    emit ModeChanged();
    // The layout shown changes with the mode.
    emit LayoutsChanged();
    Update();
}

QString Calculator::AnsEntryForm() const
{
    if (const auto *real = std::get_if<double>(&ans_))
    {
        return FromStd(progcalc::RealEntryForm(*real, realBits_));
    }
    return FromStd(progcalc::EntryForm(std::get<uint64_t>(ans_), radix_, bits_, isSigned_));
}

QString Calculator::CopyText() const
{
    if (real_)
    {
        return FromStd(progcalc::FormatDouble(progcalc::RealOf(shown_, realBits_), realBits_));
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
        return progcalc::RealDisplayBits(progcalc::ToReal(value, WordBits(), isSigned_), realBits_);
    }
    return progcalc::ToInteger(value, bits_);
}

progcalc::Value Calculator::DisplayValue(uint64_t bits) const
{
    if (real_)
    {
        return progcalc::RealOf(bits, realBits_);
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
    context.realBits = realBits_;
    context.variables = variables_;
    context.ans = ans_;
    if (pin_)
    {
        context.pin = PinBits();
    }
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
    const QString text = radix == 0 ? FromStd(progcalc::FormatDouble(progcalc::RealOf(shown_, realBits_), realBits_))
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
    SetInput(real_ ? FromStd(progcalc::RealEntryForm(progcalc::RealOf(flipped, realBits_), realBits_))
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
        // While something is pinned, the run's pinned value, when it differs.
        {"was", pin_ && progcalc::MaskToWidth(PinBits() >> low, width) != field
                    // A bit is 0 or 1; a wider run is in hex, as the run's own value is.
                    ? width == 1 ? QString::number((PinBits() >> low) & 1)
                                 : FromStd(progcalc::CopyForm(progcalc::MaskToWidth(PinBits() >> low, width), 16, width,
                                                              false))
                    : QString()},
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
        SetInput(FromStd(progcalc::EntryForm(field, radix_, bits_, real_ ? false : isSigned_)));
        return;
    }
    const uint64_t changed = how == "set"      ? shown_ | mask
                             : how == "clear"  ? shown_ & ~mask
                             : how == "invert" ? shown_ ^ mask
                                               : shown_;
    SetInput(real_ ? FromStd(progcalc::RealEntryForm(progcalc::RealOf(changed, realBits_), realBits_))
                   : FromStd(progcalc::EntryForm(changed, radix_, bits_, isSigned_)));
}

void Calculator::Copy(const QString &text) const
{
    QGuiApplication::clipboard()->setText(text);
}

QJsonObject Calculator::SaveState() const
{
    QJsonObject variables;
    for (const auto &[name, value] : variables_)
    {
        variables.insert(FromStd(name), ValueToJson(value));
    }
    QJsonArray history;
    for (const HistoryEntry &entry : history_)
    {
        history.append(
            QJsonObject{{"expression", entry.expression}, {"radix", entry.radix}, {"value", ValueToJson(entry.value)}});
    }
    QJsonArray layouts;
    for (const progcalc::Layout &layout : savedLayouts_)
    {
        layouts.append(QJsonObject{{"name", FromStd(layout.name)}, {"spec", FromStd(layout.spec)}});
    }
    return {
        {"version", STATE_VERSION},
        {"radix", radix_},
        // The integer word, which real mode keeps aside.
        {"bits", WordBits()},
        {"signed", isSigned_},
        {"real", real_},
        {"realBits", realBits_},
        {"ans", ValueToJson(ans_)},
        {"hasCommitted", hasCommitted_},
        {"lastExpression", lastExpression_},
        {"variables", variables},
        {"history", history},
        {"layout", layoutName_},
        {"colorTheme", colorTheme_},
        {"layouts", layouts},
    };
}

void Calculator::RestoreState(const QJsonObject &state)
{
    if (state.value("version").toInt() != STATE_VERSION)
    {
        return;
    }
    if (const int radix = state.value("radix").toInt(); IsRadix(radix))
    {
        radix_ = radix;
    }
    if (const int bits = state.value("bits").toInt(); IsWordSize(bits))
    {
        integerBits_ = bits;
    }
    isSigned_ = state.value("signed").toBool(isSigned_);
    real_ = state.value("real").toBool(real_);
    if (const int bits = state.value("realBits").toInt(); bits == 32 || bits == 64)
    {
        realBits_ = bits;
    }
    bits_ = real_ ? realBits_ : integerBits_;

    // Values are kept as they were, but read into the mode now, in case the file was edited.
    if (const auto ans = ValueFromJson(state.value("ans")))
    {
        ans_ = Convert(*ans);
        hasCommitted_ = state.value("hasCommitted").toBool();
        lastExpression_ = state.value("lastExpression").toString();
    }
    const QJsonObject variables = state.value("variables").toObject();
    for (auto it = variables.begin(); it != variables.end(); ++it)
    {
        if (const auto value = ValueFromJson(it.value()))
        {
            variables_[it.key().toStdString()] = *value;
        }
    }
    history_.clear();
    for (const QJsonValue &json : state.value("history").toArray())
    {
        const QJsonObject entry = json.toObject();
        const QString expression = entry.value("expression").toString();
        const int radix = entry.value("radix").toInt();
        const auto value = ValueFromJson(entry.value("value"));
        if (!expression.isEmpty() && IsRadix(radix) && value)
        {
            history_.append({expression, radix, *value});
        }
    }
    while (history_.size() > HISTORY_MAX)
    {
        history_.removeFirst();
    }
    historyIndex_ = -1;
    // Each layout is checked as if it were being saved again, so that a damaged one, or one
    // whose name a built-in layout has since taken, is left out.
    savedLayouts_.clear();
    for (const QJsonValue &json : state.value("layouts").toArray())
    {
        const QString name = json.toObject().value("name").toString();
        const QString spec = json.toObject().value("spec").toString();
        const QVariantMap check = CheckLayout(name, spec, QString());
        if (check.value("nameError").toString().isEmpty() && check.value("specError").toString().isEmpty())
        {
            savedLayouts_.push_back({name.trimmed().toStdString(), spec.simplified().toStdString()});
        }
    }
    colorTheme_ = state.value("colorTheme").toString();
    const QString layout = state.value("layout").toString();
    layoutName_ = FindLayout(layout) != nullptr ? layout : QString();

    emit ModeChanged();
    emit LayoutsChanged();
    emit ColorThemeChanged();
    Update();
}
