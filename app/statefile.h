#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

class Calculator;

// Keeps the calculator's state in a file between runs: read once at the start, and written a
// moment after anything in it changes, and again when this goes away (when the app quits).
class StateFile : public QObject
{
    Q_OBJECT

  public:
    // Tests give a path of their own; the app uses DefaultPath().
    explicit StateFile(Calculator &calculator, const QString &path = DefaultPath(), QObject *parent = nullptr);
    ~StateFile() override;

    // $XDG_STATE_HOME/progcalc/state.json, ~/.local/state when it isn't set: state rather than
    // configuration, since it changes as the calculator is used.
    static QString DefaultPath();

    // Writes the state now. Returns false, and leaves any older file whole, if it can't.
    bool Save();

  private:
    void Load();

    Calculator &calculator_;
    QString path_;
    QTimer pending_;
};
