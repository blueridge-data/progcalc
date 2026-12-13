#pragma once

#include "evaluator.h"

#include <QObject>
#include <QString>

// The calculator's state for the window: the entry, the mode, and everything the window shows.
// The engine does the work; this keeps the state between keystrokes and formats the result.
class Calculator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString input READ Input WRITE SetInput NOTIFY InputChanged)
    Q_PROPERTY(int radix READ Radix WRITE SetRadix NOTIFY ModeChanged)
    Q_PROPERTY(int bits READ Bits WRITE SetBits NOTIFY ModeChanged)
    Q_PROPERTY(bool isSigned READ IsSigned WRITE SetSigned NOTIFY ModeChanged)
    Q_PROPERTY(QString result READ Result NOTIFY DisplayChanged)
    Q_PROPERTY(QString message READ Message NOTIFY DisplayChanged)
    Q_PROPERTY(QString assignedName READ AssignedName NOTIFY DisplayChanged)
    Q_PROPERTY(QString flags READ Flags NOTIFY DisplayChanged)
    Q_PROPERTY(QString hex READ Hex NOTIFY DisplayChanged)
    Q_PROPERTY(QString dec READ Dec NOTIFY DisplayChanged)
    Q_PROPERTY(QString decNote READ DecNote NOTIFY DisplayChanged)
    Q_PROPERTY(QString oct READ Oct NOTIFY DisplayChanged)
    Q_PROPERTY(QString bin READ Bin NOTIFY DisplayChanged)
    Q_PROPERTY(bool hasCommitted READ HasCommitted NOTIFY DisplayChanged)

  public:
    explicit Calculator(QObject *parent = nullptr);

    QString Input() const;
    void SetInput(const QString &input);
    int Radix() const;
    void SetRadix(int radix);
    int Bits() const;
    void SetBits(int bits);
    bool IsSigned() const;
    void SetSigned(bool isSigned);

    QString Result() const;
    QString Message() const;
    QString AssignedName() const;
    QString Flags() const;
    QString Hex() const;
    QString Dec() const;
    QString DecNote() const;
    QString Oct() const;
    QString Bin() const;
    bool HasCommitted() const;

    // Commits the entry's result as ans (and to its variable, for "name = ...") and clears it.
    Q_INVOKABLE void Commit();
    // Clears the entry; on an empty entry, resets ans to 0.
    Q_INVOKABLE void Clear();
    Q_INVOKABLE void CycleRadix(int step);
    Q_INVOKABLE void CycleBits();
    // The last result as it would be typed, to continue from it.
    Q_INVOKABLE QString AnsEntryForm() const;
    // The shown result with a C-style prefix, as copied.
    Q_INVOKABLE QString CopyText() const;
    Q_INVOKABLE void CopyResult() const;

  signals:
    void InputChanged();
    void ModeChanged();
    void DisplayChanged();

  private:
    void Update();
    progcalc::Context MakeContext() const;

    QString input_;
    int radix_ = 10;
    int bits_ = 32;
    bool isSigned_ = false;
    progcalc::Variables variables_;
    uint64_t ans_ = 0;
    bool hasCommitted_ = false;

    // The live result, or the last valid one while the entry doesn't parse.
    uint64_t shown_ = 0;
    QString message_;
    QString assignedName_;
    progcalc::Flags flags_;
};
