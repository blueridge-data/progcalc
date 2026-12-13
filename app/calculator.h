#pragma once

#include "evaluator.h"

#include <QObject>
#include <QString>
#include <QVariantMap>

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
    QString Oct() const;
    QString Bin() const;
    // In real mode, the shown double and its sign, exponent and mantissa; otherwise empty.
    QString F64() const;
    QString F64Fields() const;
    bool HasCommitted() const;
    QString BitString() const;
    QString LastExpression() const;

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

  signals:
    void InputChanged();
    void ModeChanged();
    void DisplayChanged();

  private:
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
    progcalc::Variables variables_;
    progcalc::Value ans_ = uint64_t{0};
    bool hasCommitted_ = false;
    QString lastExpression_;

    // The entry's value, to commit; and the bits shown, which stay the last valid ones while the
    // entry doesn't parse.
    progcalc::Value value_ = uint64_t{0};
    uint64_t shown_ = 0;
    QString message_;
    QString assignedName_;
    progcalc::Flags flags_;
};
