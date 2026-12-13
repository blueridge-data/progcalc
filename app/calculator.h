#pragma once

#include "evaluator.h"
#include "layout.h"

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <optional>

// The calculator's state for the window: the entry, the mode, and everything the window shows.
// The engine does the work; this keeps the state between keystrokes and formats the result.
//
// What the window shows is a bit pattern: the integer masked to the word, or in real mode the
// IEEE-754 bits of a double in a 64-bit word.
class Calculator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString input READ Input WRITE SetInput NOTIFY InputChanged)
    Q_PROPERTY(int radix READ Radix WRITE SetRadix NOTIFY ModeChanged)
    Q_PROPERTY(int bits READ Bits WRITE SetBits NOTIFY ModeChanged)
    Q_PROPERTY(bool isSigned READ IsSigned WRITE SetSigned NOTIFY ModeChanged)
    Q_PROPERTY(bool real READ Real NOTIFY ModeChanged)
    Q_PROPERTY(QString result READ Result NOTIFY DisplayChanged)
    Q_PROPERTY(QString message READ Message NOTIFY DisplayChanged)
    Q_PROPERTY(QString assignedName READ AssignedName NOTIFY DisplayChanged)
    Q_PROPERTY(QString flags READ Flags NOTIFY DisplayChanged)
    Q_PROPERTY(QString hex READ Hex NOTIFY DisplayChanged)
    Q_PROPERTY(QString dec READ Dec NOTIFY DisplayChanged)
    // Signed with the sign bit set, or in float mode below zero.
    Q_PROPERTY(bool negative READ Negative NOTIFY DisplayChanged)
    Q_PROPERTY(QString decNote READ DecNote NOTIFY DisplayChanged)
    Q_PROPERTY(QString oct READ Oct NOTIFY DisplayChanged)
    Q_PROPERTY(QString bin READ Bin NOTIFY DisplayChanged)
    Q_PROPERTY(QString f64 READ F64 NOTIFY DisplayChanged)
    Q_PROPERTY(QString f64Fields READ F64Fields NOTIFY DisplayChanged)
    Q_PROPERTY(bool hasCommitted READ HasCommitted NOTIFY DisplayChanged)
    // The shown bits, most significant first, one character per bit of the word.
    Q_PROPERTY(QString bitString READ BitString NOTIFY DisplayChanged)
    // The last committed expression, shown above its result until the next one.
    Q_PROPERTY(QString lastExpression READ LastExpression NOTIFY DisplayChanged)
    // The history, newest first, as {index, expression, result, entry}: the expression and its
    // result in the current base, and the result as it would be typed.
    Q_PROPERTY(QVariantList history READ HistoryList NOTIFY ListsChanged)
    // ans, then the variables by name, as {name, value, real, ans}, the value in the current base.
    Q_PROPERTY(QVariantList variables READ VariableList NOTIFY ListsChanged)
    // The layouts to pick from, built-in ones first, as {name, spec, builtIn}.
    Q_PROPERTY(QVariantList layouts READ LayoutList NOTIFY LayoutsChanged)
    // The layout whose fields are shown, or empty for none. Real mode always shows IEEE double; the
    // layout picked in integer mode comes back when it ends.
    Q_PROPERTY(QString layout READ LayoutName WRITE SetLayoutName NOTIFY LayoutsChanged)
    // The color theme chosen in the window, kept with the rest of the state; empty for System.
    Q_PROPERTY(QString colorTheme READ ColorTheme WRITE SetColorTheme NOTIFY ColorThemeChanged)
    // The shown layout's fields in the word, highest first, as {name, high, low, width, clipped,
    // color, value, dec}: high is cut to the word (clipped says so), color numbers the fields so
    // neighbours differ, and value is the field read on its own, in the current base.
    Q_PROPERTY(QVariantList fields READ FieldList NOTIFY DisplayChanged)
    // For each bit, from bit 0, the index in fields of the field it is in, or -1.
    Q_PROPERTY(QVariantList bitFields READ BitFields NOTIFY DisplayChanged)
    // Whether a value is pinned to compare the shown one against.
    Q_PROPERTY(bool pinned READ Pinned NOTIFY DisplayChanged)
    // The pinned bits as bitString has the shown ones, or empty when nothing is pinned.
    Q_PROPERTY(QString pinBitString READ PinBitString NOTIFY DisplayChanged)
    // How the shown value differs from the pinned one: {pin, label, xor, count, differ, on, off},
    // the values in hex, and differ, on and off as the bits that differ, turned on and turned
    // off, highest first with runs as hi:lo ("7:6 4 0"). label is the history expression the pin
    // came from, if it did. Empty when nothing is pinned.
    Q_PROPERTY(QVariantMap compare READ Compare NOTIFY DisplayChanged)

  public:
    explicit Calculator(QObject *parent = nullptr);

    QString Input() const;
    void SetInput(const QString &input);
    int Radix() const;
    void SetRadix(int radix);
    int Bits() const;
    // Ignored in real mode, whose word is always 64 bits.
    void SetBits(int bits);
    bool IsSigned() const;
    void SetSigned(bool isSigned);
    bool Real() const;

    QString Result() const;
    QString Message() const;
    QString AssignedName() const;
    QString Flags() const;
    QString Hex() const;
    QString Dec() const;
    QString DecNote() const;
    bool Negative() const;
    QString Oct() const;
    QString Bin() const;
    // In real mode, the shown double and its sign, exponent and mantissa; otherwise empty.
    QString F64() const;
    QString F64Fields() const;
    bool HasCommitted() const;
    QString BitString() const;
    QString LastExpression() const;
    QVariantList HistoryList() const;
    QVariantList VariableList() const;
    QVariantList LayoutList() const;
    QString LayoutName() const;
    void SetLayoutName(const QString &name);
    QString ColorTheme() const;
    void SetColorTheme(const QString &theme);
    QVariantList FieldList() const;
    QVariantList BitFields() const;
    bool Pinned() const;
    QString PinBitString() const;
    QVariantMap Compare() const;

    // Commits the entry's result as ans (and to its variable, for "name = ...") and clears it.
    Q_INVOKABLE void Commit();
    // Clears the entry; on an empty entry, resets ans to 0.
    Q_INVOKABLE void Clear();
    Q_INVOKABLE void CycleRadix(int step);
    Q_INVOKABLE void CycleBits();
    // Switches between integer and real mode. Real mode evaluates in doubles in a 64-bit word;
    // integer mode returns to the word size it had. ans and the shown value are converted.
    Q_INVOKABLE void ToggleReal();
    // The last result as it would be typed, to continue from it.
    Q_INVOKABLE QString AnsEntryForm() const;
    // The shown result with a C-style prefix, as copied; in real mode, the double.
    Q_INVOKABLE QString CopyText() const;
    Q_INVOKABLE void CopyResult() const;
    // Copies the shown value in one base (16, 10, 8 or 2) with its C-style prefix, or in real mode
    // with radix 0, the double. Returns what was copied.
    Q_INVOKABLE QString CopyBase(int radix) const;
    // Flips one bit of the shown value (bit 0 is the least significant) and replaces the entry with
    // the result, written in the input base.
    Q_INVOKABLE void FlipBit(int bit);
    // A run of bits of the shown value, from high down to low inclusive, read as a number on its
    // own: its width, value in each base and as signed, how many ones, the mask that selects it,
    // and for a single bit its weight and the byte it is in.
    Q_INVOKABLE QVariantMap BitRange(int high, int low) const;
    // Sets, clears or inverts a run of bits, or keeps only the run, shifted down ("extract"); the
    // entry becomes the result, written in the input base.
    Q_INVOKABLE void ChangeBits(int high, int low, const QString &how);
    Q_INVOKABLE void Copy(const QString &text) const;

    // Recall the previous or next committed expression into the entry, written in the current
    // base, as a shell's history does; going past the newest brings back what was being typed.
    // Each returns whether it moved.
    Q_INVOKABLE bool HistoryPrevious();
    Q_INVOKABLE bool HistoryNext();
    // Puts one history entry (by the index HistoryList gives) in the entry; ↑ and ↓ go on from it.
    Q_INVOKABLE void RecallHistory(int index);
    // Removes one history entry (by the index HistoryList gives), or all of them. ans, the
    // variables and the last expression stay.
    Q_INVOKABLE void ForgetHistoryEntry(int index);
    Q_INVOKABLE void ClearHistory();
    Q_INVOKABLE void ForgetVariable(const QString &name);

    // Pins the shown value to compare against, or unpins it; pins a history entry's value (by the
    // index HistoryList gives), in place of any pin; or unpins. Not kept between runs: a
    // comparison is for now. pin can then be used in expressions.
    Q_INVOKABLE void TogglePin();
    Q_INVOKABLE void PinHistoryEntry(int index);
    Q_INVOKABLE void Unpin();

    // Checks a layout as it is being written, to save as name in place of original (empty for a
    // new one): {nameError, specError, fields}, the fields as {name, high, low}, highest first.
    Q_INVOKABLE QVariantMap CheckLayout(const QString &name, const QString &spec, const QString &original) const;
    // Saves a layout CheckLayout passes and shows it; returns the first error otherwise.
    Q_INVOKABLE QString SaveLayout(const QString &name, const QString &spec, const QString &original);
    // Forgets a layout of the user's; built-in ones stay.
    Q_INVOKABLE void DeleteLayout(const QString &name);
    // Sets a run of bits to a value typed in the current base (an expression, as in the entry), and
    // the entry becomes the result. A negative value is written in the run's two's complement.
    // Returns why it can't, if it can't: it doesn't read, or doesn't fit.
    Q_INVOKABLE QString SetField(int high, int low, const QString &text);

    // Everything worth keeping between runs: the modes, ans, the variables, the last expression,
    // the history and the color theme. Restoring ignores anything missing or malformed, field by
    // field.
    QJsonObject SaveState() const;
    void RestoreState(const QJsonObject &state);

  signals:
    // Something SaveState would save has changed.
    void StateChanged();
    void ListsChanged();
    void LayoutsChanged();
    void InputChanged();
    void ModeChanged();
    void ColorThemeChanged();
    void DisplayChanged();

  private:
    struct HistoryEntry
    {
        QString expression;
        // The base it was typed in, which its numbers are written in.
        int radix;
        progcalc::Value value;
    };

    // A layout by name, built-in or the user's, or nullptr.
    const progcalc::Layout *FindLayout(const QString &name) const;
    // The shown layout's fields, highest first, or none.
    std::vector<progcalc::Field> ShownFields() const;
    // What field i of fields makes of bits through its view: {view, local, viewError}, all empty
    // for a field without one.
    static QVariantMap ViewOf(const std::vector<progcalc::Field> &fields, size_t i, uint64_t bits, int wordBits);
    // The pinned value's bits as the shown ones are; only while something is pinned.
    uint64_t PinBits() const;
    void SetPin(std::optional<progcalc::Value> pin, const QString &label);

    QString ExpressionInCurrentBase(const HistoryEntry &entry) const;
    // A value as the result shows it, and as it would be typed, in the current mode and base.
    QString ShownForm(const progcalc::Value &value) const;
    QString TypedForm(const progcalc::Value &value) const;

    // As many history entries as progcalc.el keeps.
    static constexpr int HISTORY_MAX = 200;

    // Sets the entry without leaving the history, as recalling an entry does.
    void ReplaceInput(const QString &input);
    void ShowHistoryEntry();
    void Update();
    progcalc::Context MakeContext() const;
    // The word integers are read in, even in real mode.
    int WordBits() const;
    // A value as the current mode holds it: a double in real mode, an integer otherwise.
    progcalc::Value Convert(const progcalc::Value &value) const;
    // The bits shown for a value in the current mode.
    uint64_t DisplayBits(const progcalc::Value &value) const;
    // The value shown bits stand for in the current mode.
    progcalc::Value DisplayValue(uint64_t bits) const;

    QString input_;
    int radix_ = 10;
    int bits_ = 32;
    bool isSigned_ = false;
    bool real_ = false;
    // The word size to return to when real mode ends.
    int integerBits_ = 32;
    // Real mode's size: 64 for doubles, 32 for floats. Kept aside, as the integer word is, while
    // the other mode is on.
    int realBits_ = 64;
    progcalc::Variables variables_;
    progcalc::Value ans_ = uint64_t{0};
    bool hasCommitted_ = false;
    QString lastExpression_;
    // Oldest first. While recalling, the index of the entry shown and what was typed before.
    QList<HistoryEntry> history_;
    int historyIndex_ = -1;
    QString historyDraft_;
    // The user's layouts, in the order they were made, and the one picked, if any.
    std::vector<progcalc::Layout> savedLayouts_;
    QString layoutName_;
    QString colorTheme_;
    // The pinned value, kept as ans is so that each mode reads it in its own way, and the history
    // expression it came from, if any.
    std::optional<progcalc::Value> pin_;
    QString pinLabel_;

    // The entry's value, to commit; and the bits shown, which stay the last valid ones while the
    // entry doesn't parse.
    progcalc::Value value_ = uint64_t{0};
    uint64_t shown_ = 0;
    QString message_;
    QString assignedName_;
    progcalc::Flags flags_;
};
