// Theme watching follows Omarchy's app template and Omacut (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

namespace
{

const QString PORTAL_SERVICE = "org.freedesktop.portal.Desktop";
const QString PORTAL_PATH = "/org/freedesktop/portal/desktop";
const QString PORTAL_SETTINGS = "org.freedesktop.portal.Settings";
const QString APPEARANCE = "org.freedesktop.appearance";
const QString GNOME_INTERFACE = "org.gnome.desktop.interface";

// Without Omarchy: neutral surfaces in the desktop's light or dark, and Ubuntu's orange, for when
// Ubuntu's own accent isn't known.
const QHash<QString, QColor> &DarkFallback()
{
    static const QHash<QString, QColor> colors{
        {"accent", QColor("#e95420")}, {"background", QColor("#242424")}, {"foreground", QColor("#ececec")},
        {"red", QColor("#f66151")},    {"yellow", QColor("#f6d32d")},     {"green", QColor("#8ff0a4")},
        {"blue", QColor("#99c1f1")},   {"magenta", QColor("#dc8add")},    {"cyan", QColor("#93ddc2")},
    };
    return colors;
}

const QHash<QString, QColor> &LightFallback()
{
    static const QHash<QString, QColor> colors{
        {"accent", QColor("#e95420")}, {"background", QColor("#fafafa")}, {"foreground", QColor("#2e3436")},
        {"red", QColor("#c01c28")},    {"yellow", QColor("#9c6e03")},     {"green", QColor("#26a269")},
        {"blue", QColor("#1c71d8")},   {"magenta", QColor("#9141ac")},    {"cyan", QColor("#0e7c86")},
    };
    return colors;
}

// Older and hand-made themes name some colors differently. Each key takes the first of its other
// names the theme has, in the order Omarchy's own resolver tries them.
const QList<QStringList> &Aliases()
{
    static const QList<QStringList> aliases{
        {"background", "bg", "color0"},
        {"foreground", "fg", "color7"},
        {"red", "color1"},
        {"green", "color2"},
        {"yellow", "color3"},
        {"blue", "color4"},
        {"magenta", "color5", "purple"},
        {"cyan", "color6"},
    };
    return aliases;
}

double Luminance(const QColor &color)
{
    const auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    return .2126 * linear(color.redF()) + .7152 * linear(color.greenF()) + .0722 * linear(color.blueF());
}

// from moved toward to by the given share.
QColor Mix(const QColor &from, const QColor &to, double share)
{
    return QColor::fromRgbF(static_cast<float>(from.redF() + (to.redF() - from.redF()) * share),
                            static_cast<float>(from.greenF() + (to.greenF() - from.greenF()) * share),
                            static_cast<float>(from.blueF() + (to.blueF() - from.blueF()) * share));
}

} // namespace

Theme::Theme(QObject *parent, const QString &themeDirectory, const QString &hyprctl, const QString &hyprlandEvents,
             bool followDesktopSettings, const QString &userThemes)
    : QObject(parent),
      directory_(themeDirectory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : themeDirectory)
{
    // Tests, which give a theme directory, give their own user themes or none, so the real ones
    // are never read.
    themeFolders_ << ":/themes";
    if (!userThemes.isEmpty())
    {
        userThemes_ = userThemes;
        themeFolders_ << userThemes_;
    }
    else if (themeDirectory.isEmpty())
    {
        // Listed most important first; read last, so they take the place of the others.
        QStringList installed = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
        std::reverse(installed.begin(), installed.end());
        for (const QString &folder : installed)
        {
            themeFolders_ << folder + "/progcalc/themes";
        }
        userThemes_ = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/progcalc/themes";
    }

    debounce_.setSingleShot(true);
    debounce_.setInterval(80);
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this] { debounce_.start(); });
    connect(&watcher_, &QFileSystemWatcher::fileChanged, this, [this] { debounce_.start(); });
    connect(&debounce_, &QTimer::timeout, this, &Theme::ReloadTheme);

    // Corners follow Hyprland's effective rounding, which themes and personal overrides can both
    // set, so hyprctl is asked rather than its config read. Without Hyprland they stay sharp.
    const bool hyprland = themeDirectory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
    hyprctl_ = !hyprctl.isEmpty() ? hyprctl : hyprland ? QStandardPaths::findExecutable("hyprctl") : QString();
    roundingTimeout_.setSingleShot(true);
    roundingTimeout_.setInterval(500);
    connect(&roundingTimeout_, &QTimer::timeout, &roundingProcess_, &QProcess::kill);
    connect(&roundingProcess_, &QProcess::errorOccurred, this, [this] { roundingTimeout_.stop(); });
    connect(&roundingProcess_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        roundingTimeout_.stop();
        const auto value = QJsonDocument::fromJson(roundingProcess_.readAllStandardOutput()).object().value("int");
        if (code == 0 && status == QProcess::NormalExit && value.isDouble() && value.toInt(-1) >= 0 &&
            value.toInt() != radius_)
        {
            radius_ = value.toInt();
            emit Changed();
        }
        if (roundingAgain_)
        {
            roundingAgain_ = false;
            RefreshRounding();
        }
    });

    // Hyprland announces a reload on its event socket once the new values are in effect, so the
    // rounding is asked for again then rather than polled.
    const QString events = !hyprlandEvents.isEmpty() ? hyprlandEvents
                           : hyprland                ? qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" +
                                            qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket2.sock"
                                      : QString();
    connect(&events_, &QLocalSocket::readyRead, this, [this] {
        while (events_.canReadLine())
        {
            if (events_.readLine().startsWith("configreloaded>>"))
            {
                RefreshRounding();
            }
        }
    });
    // Asked again on every connection, since a reload may have come in between.
    connect(&events_, &QLocalSocket::connected, this, [this] {
        reconnect_.setInterval(1000);
        RefreshRounding();
    });
    // A socket that can't be reached or drops is tried again, less often each time.
    reconnect_.setSingleShot(true);
    reconnect_.setInterval(1000);
    connect(&events_, &QLocalSocket::disconnected, &reconnect_, qOverload<>(&QTimer::start));
    connect(&events_, &QLocalSocket::errorOccurred, &reconnect_, qOverload<>(&QTimer::start));
    connect(&reconnect_, &QTimer::timeout, this, [this, events] {
        reconnect_.setInterval(std::min(reconnect_.interval() * 2, 60000));
        events_.abort();
        events_.connectToServer(events, QIODevice::ReadOnly);
    });
    if (!events.isEmpty())
    {
        events_.connectToServer(events, QIODevice::ReadOnly);
    }

    // The desktop's settings come through the settings portal, asked for without blocking (a
    // portal that is still starting can take seconds) and followed as they change.
    if (followDesktopSettings)
    {
        QDBusConnection::sessionBus().connect(PORTAL_SERVICE, PORTAL_PATH, PORTAL_SETTINGS, "SettingChanged", this,
                                              SLOT(OnSettingChanged(QString, QString, QDBusVariant)));
        ReadDesktopSetting(APPEARANCE, "color-scheme");
        ReadDesktopSetting(GNOME_INTERFACE, "text-scaling-factor");
        // Ubuntu keeps its accent in the theme's name.
        ReadDesktopSetting(GNOME_INTERFACE, "gtk-theme");
    }

    RefreshRounding();
    ReloadTheme();
}

Theme::~Theme()
{
    // Nothing reconnects or asks again while the members go.
    events_.disconnect();
    roundingProcess_.disconnect();
    if (roundingProcess_.state() != QProcess::NotRunning)
    {
        roundingProcess_.kill();
        roundingProcess_.waitForFinished(1000);
    }
}

QColor Theme::Accent() const
{
    return Color("accent");
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QColor Theme::AccentForeground() const
{
    return Luminance(Accent()) > .179 ? QColor("black") : QColor("white");
}

QColor Theme::Role(const QString &role, const QString &fallback) const
{
    return colors_.value(role, Color(fallback));
}

// The chosen word size, signedness and mode stand apart from the accent, in orange where a theme
// has one.
QColor Theme::Mode() const
{
    return colors_.value("top_bar", colors_.value("orange", Accent()));
}

QColor Theme::ModeForeground() const
{
    return Luminance(Mode()) > .179 ? QColor("black") : QColor("white");
}

QColor Theme::SetBits() const
{
    return Role("set_bits", "cyan");
}

QColor Theme::Operators() const
{
    return Role("operators", "magenta");
}

QColor Theme::Variables() const
{
    return Role("variables", "yellow");
}

QColor Theme::Negative() const
{
    return Role("negative", "red");
}

QColor Theme::ActiveBase() const
{
    return Role("active_base", "green");
}

QColor Theme::Background() const
{
    return Color("background");
}

QColor Theme::Foreground() const
{
    return Color("foreground");
}

QColor Theme::Surface() const
{
    if (colors_.contains("lighter_background") && !light_)
    {
        return colors_.value("lighter_background");
    }
    return Mix(Background(), Foreground(), light_ ? 0.04 : 0.06);
}

// Borders, dimmed text and selections take the theme's own colors for them, as Omarchy's apps do,
// and are mixed from background and foreground where a theme doesn't give them.
QColor Theme::Border() const
{
    return colors_.value("muted", Mix(Background(), Foreground(), 0.16));
}

QColor Theme::Muted() const
{
    // Some themes set light_foreground to the foreground itself, which would leave nothing dimmed.
    const QColor dimmed = colors_.value("light_foreground");
    return dimmed.isValid() && dimmed != Foreground() ? dimmed : Mix(Foreground(), Background(), 0.42);
}

QColor Theme::Faint() const
{
    return colors_.value("dark_foreground", Mix(Foreground(), Background(), 0.72));
}

QColor Theme::Selection() const
{
    const QColor accent = Accent();
    return colors_.value("selection", QColor::fromRgbF(accent.redF(), accent.greenF(), accent.blueF(), 0.4f));
}

QColor Theme::Red() const
{
    return Color("red");
}

QColor Theme::Yellow() const
{
    return Color("yellow");
}

QColor Theme::Green() const
{
    return Color("green");
}

QColor Theme::Blue() const
{
    return Color("blue");
}

QColor Theme::Magenta() const
{
    return Color("magenta");
}

QColor Theme::Cyan() const
{
    return Color("cyan");
}

bool Theme::Light() const
{
    return light_;
}

int Theme::Radius() const
{
    return radius_;
}

double Theme::TextScale() const
{
    return textScale_;
}

Theme::Palette Theme::ReadThemeColors(const QString &path)
{
    Palette palette;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return palette;
    }

    static const QRegularExpression entry(
        R"re(^\s*([a-z0-9_]+)\s*=\s*(["']?)(#[0-9a-fA-F]{6}|light|dark)\2\s*(#.*)?$)re");
    static const QRegularExpression nameEntry(R"re(^\s*name\s*=\s*(["'])(.+?)\1\s*(#.*)?$)re");
    QHash<QString, QString> modes;
    while (!file.atEnd())
    {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (const auto name = nameEntry.match(line); name.hasMatch())
        {
            palette.name = name.captured(2);
            continue;
        }
        const auto match = entry.match(line);
        if (!match.hasMatch())
        {
            continue;
        }
        const QString key = match.captured(1);
        const QString value = match.captured(3);
        if (value.startsWith('#'))
        {
            palette.colors.insert(key, QColor(value));
        }
        else
        {
            modes.insert(key, value);
        }
    }
    for (const QStringList &names : Aliases())
    {
        for (const QString &name : names.mid(1))
        {
            if (!palette.colors.contains(names.first()) && palette.colors.contains(name))
            {
                palette.colors.insert(names.first(), palette.colors.value(name));
            }
        }
    }

    // The theme's own mode, a light.mode file beside it, or failing both a light background.
    QString mode = modes.value("mode", modes.value("theme_type"));
    if (mode.isEmpty() && QFileInfo::exists(QFileInfo(path).absolutePath() + "/light.mode"))
    {
        mode = "light";
    }
    if (mode.isEmpty() && palette.colors.contains("background"))
    {
        const QColor background = palette.colors.value("background");
        mode = background.red() + background.green() + background.blue() > 382 ? "light" : "dark";
    }
    palette.light = mode == "light";
    palette.hasMode = !mode.isEmpty();
    return palette;
}

QColor Theme::YaruAccent(const QString &themeName)
{
    // Yaru's accent colors, as Ubuntu's Settings offers them since 22.04.
    static const QHash<QString, QColor> accents{
        {"", QColor("#e95420")},      {"bark", QColor("#787859")},     {"sage", QColor("#657b69")},
        {"olive", QColor("#4b8501")}, {"viridian", QColor("#03875b")}, {"prussiangreen", QColor("#308280")},
        {"blue", QColor("#0073e5")},  {"purple", QColor("#7764d8")},   {"magenta", QColor("#b34cb3")},
        {"red", QColor("#da3450")},
    };
    if (!themeName.startsWith("Yaru"))
    {
        return {};
    }
    // Yaru, Yaru-dark, Yaru-blue or Yaru-blue-dark.
    QString accent = themeName.mid(4);
    if (accent.endsWith("-dark"))
    {
        accent.chop(5);
    }
    if (accent.startsWith('-'))
    {
        accent.remove(0, 1);
    }
    return accents.value(accent);
}

void Theme::OnSettingChanged(const QString &group, const QString &key, const QDBusVariant &value)
{
    ApplyDesktopSetting(group, key, value.variant());
}

QColor Theme::Color(const QString &key) const
{
    if (const auto color = colors_.constFind(key); color != colors_.constEnd())
    {
        return *color;
    }
    if (key == "accent" && usesDesktopAccent_ && desktopAccent_.isValid())
    {
        return desktopAccent_;
    }
    const auto &fallback = light_ ? LightFallback() : DarkFallback();
    return fallback.value(key, fallback.value("foreground"));
}

void Theme::ReloadTheme()
{
    const QStringList watched = watcher_.files() + watcher_.directories();
    if (!watched.isEmpty())
    {
        watcher_.removePaths(watched);
    }

    // A theme switch replaces symlinks and files, so the parents are watched too and the watch is
    // set up again after every change. Watching the nearest existing ancestor means installing
    // Omarchy later works without restarting.
    QString ancestor = directory_;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
    {
        ancestor = QFileInfo(ancestor).absolutePath();
    }
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), directory_, directory_ + "/theme",
                           directory_ + "/theme/colors.toml"};
    // The user's themes, each file, and their folder or the nearest folder there is, for when it's
    // made.
    if (!userThemes_.isEmpty())
    {
        QString folder = userThemes_;
        while (!QFileInfo::exists(folder) && folder != "/")
        {
            folder = QFileInfo(folder).absolutePath();
        }
        candidates << folder;
        for (const QFileInfo &file : QDir(userThemes_).entryInfoList({"*.toml"}, QDir::Files))
        {
            candidates << file.absoluteFilePath();
        }
    }
    candidates.removeDuplicates();
    for (const QString &path : candidates)
    {
        if (QFileInfo::exists(path))
        {
            watcher_.addPath(path);
        }
    }

    const QStringList themesBefore = Themes();
    LoadThemes();

    // The chosen theme; or System: Omarchy's theme where there is one, the built-in palette and
    // the desktop's accent where there isn't.
    Palette palette;
    bool usesDesktopAccent = false;
    const ThemeFile *chosen = FindTheme(requested_);
    if (chosen != nullptr)
    {
        palette = chosen->palette;
        followsDesktopLight_ = !palette.hasMode;
    }
    else
    {
        palette = ReadThemeColors(directory_ + "/theme/colors.toml");
        usesDesktopAccent = palette.colors.isEmpty();
        followsDesktopLight_ = palette.colors.isEmpty();
    }
    const QString selected = chosen != nullptr ? chosen->id : QString();
    const bool light = followsDesktopLight_ ? desktopPrefersLight_ : palette.light;
    if (palette.colors != colors_ || light != light_ || usesDesktopAccent != usesDesktopAccent_ ||
        selected != selected_ || Themes() != themesBefore)
    {
        colors_ = palette.colors;
        light_ = light;
        usesDesktopAccent_ = usesDesktopAccent;
        selected_ = selected;
        emit Changed();
    }
}

void Theme::LoadThemes()
{
    QHash<QString, ThemeFile> byId;
    for (const QString &folder : themeFolders_)
    {
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.toml"}, QDir::Files))
        {
            Palette palette = ReadThemeColors(file.absoluteFilePath());
            if (palette.colors.isEmpty())
            {
                continue;
            }
            const QString id = file.completeBaseName();
            const QString name = palette.name.isEmpty() ? id : palette.name;
            byId.insert(id, {id, name, palette});
        }
    }
    themes_ = byId.values();
    std::sort(themes_.begin(), themes_.end(), [](const ThemeFile &a, const ThemeFile &b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
}

const Theme::ThemeFile *Theme::FindTheme(const QString &id) const
{
    for (const ThemeFile &theme : themes_)
    {
        if (theme.id == id)
        {
            return &theme;
        }
    }
    return nullptr;
}

QString Theme::Selected() const
{
    return selected_;
}

void Theme::SetSelected(const QString &selected)
{
    if (selected != requested_)
    {
        requested_ = selected;
        ReloadTheme();
    }
}

QString Theme::Name() const
{
    const ThemeFile *theme = FindTheme(selected_);
    return theme != nullptr ? theme->name : QStringLiteral("System");
}

QStringList Theme::Themes() const
{
    QStringList ids;
    for (const ThemeFile &theme : themes_)
    {
        ids << theme.id;
    }
    return ids;
}

QString Theme::Neighbour(int step) const
{
    const QStringList choices = QStringList{QString()} + Themes();
    const int at = std::max<int>(0, choices.indexOf(selected_));
    const int count = static_cast<int>(choices.size());
    return choices.at(((at + step) % count + count) % count);
}

void Theme::RefreshRounding()
{
    if (hyprctl_.isEmpty())
    {
        return;
    }
    // A query still running may have read the value from before the reload.
    if (roundingProcess_.state() != QProcess::NotRunning)
    {
        roundingAgain_ = true;
        return;
    }
    roundingProcess_.start(hyprctl_, {"-j", "getoption", "decoration:rounding"});
    roundingTimeout_.start();
}

void Theme::ReadDesktopSetting(const QString &group, const QString &key)
{
    QDBusMessage message = QDBusMessage::createMethodCall(PORTAL_SERVICE, PORTAL_PATH, PORTAL_SETTINGS, "ReadOne");
    message << group << key;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, group, key](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *call;
        if (!reply.isError())
        {
            ApplyDesktopSetting(group, key, reply.value().variant());
        }
    });
}

void Theme::ApplyDesktopSetting(const QString &group, const QString &key, const QVariant &value)
{
    if (group == APPEARANCE && key == "color-scheme")
    {
        // 1 is "prefer dark"; 0, no preference, is light on GNOME.
        desktopPrefersLight_ = value.toUInt() != 1;
        if (followsDesktopLight_ && light_ != desktopPrefersLight_)
        {
            light_ = desktopPrefersLight_;
            emit Changed();
        }
    }
    else if (group == GNOME_INTERFACE && key == "gtk-theme")
    {
        const QColor accent = YaruAccent(value.toString());
        if (accent != desktopAccent_)
        {
            desktopAccent_ = accent;
            emit Changed();
        }
    }
    else if (group == GNOME_INTERFACE && key == "text-scaling-factor")
    {
        const double scale = value.toDouble();
        if (scale > 0 && !qFuzzyCompare(scale, textScale_))
        {
            textScale_ = scale;
            emit Changed();
        }
    }
}
