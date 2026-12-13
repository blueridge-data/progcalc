#include "statefile.h"

#include "calculator.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

StateFile::StateFile(Calculator &calculator, const QString &path, QObject *parent)
    : QObject(parent), calculator_(calculator), path_(path)
{
    Load();

    // Changes come in bursts (cycling through word sizes, say), so they are written together.
    pending_.setSingleShot(true);
    pending_.setInterval(300);
    connect(&pending_, &QTimer::timeout, this, &StateFile::Save);
    connect(&calculator_, &Calculator::StateChanged, &pending_, qOverload<>(&QTimer::start));
}

StateFile::~StateFile()
{
    if (pending_.isActive())
    {
        Save();
    }
}

QString StateFile::DefaultPath()
{
    QString state = qEnvironmentVariable("XDG_STATE_HOME");
    // The spec says a relative path is invalid and to be ignored.
    if (state.isEmpty() || QDir::isRelativePath(state))
    {
        state = QDir::homePath() + "/.local/state";
    }
    return state + "/progcalc/state.json";
}

bool StateFile::Save()
{
    pending_.stop();
    if (!QDir().mkpath(QFileInfo(path_).absolutePath()))
    {
        qWarning().noquote() << "progcalc: can't create the folder for" << path_;
        return false;
    }
    // Written to a temporary file and renamed over the old one, so a crash mid-write leaves the
    // last good state rather than half of a new one.
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(calculator_.SaveState()).toJson()) < 0 ||
        !file.commit())
    {
        qWarning().noquote() << "progcalc: can't save" << path_ << ":" << file.errorString();
        return false;
    }
    return true;
}

void StateFile::Load()
{
    QFile file(path_);
    if (!file.exists())
    {
        return;
    }
    if (!file.open(QIODevice::ReadOnly))
    {
        qWarning().noquote() << "progcalc: can't read" << path_ << ":" << file.errorString();
        return;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    file.close();
    if (error.error != QJsonParseError::NoError || !document.isObject())
    {
        // Set aside rather than overwritten by the next save, in case it can be mended by hand.
        const QString aside = path_ + ".unreadable-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
        qWarning().noquote() << "progcalc:" << path_ << "isn't valid state (" << error.errorString() << "); moved to"
                             << aside;
        QFile::rename(path_, aside);
        return;
    }
    calculator_.RestoreState(document.object());
}
