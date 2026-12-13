#pragma once

#include <QColor>
#include <QDBusVariant>
#include <QFileSystemWatcher>
#include <QHash>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>

// The colors, corner rounding and text size the window follows, live.
//
// On Omarchy, the palette comes from the current theme's colors.toml and the rounding from
// Hyprland. Elsewhere, such as GNOME on Ubuntu, a built-in palette follows the desktop's light or
// dark preference and Ubuntu's accent color, and ~/.config/progcalc/colors.toml, in Omarchy's
// format, overrides any of its colors. The text size follows GNOME's text scaling factor, which
// Omarchy also sets.
class Theme : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor accent READ Accent NOTIFY Changed)
    Q_PROPERTY(QColor accentForeground READ AccentForeground NOTIFY Changed)
    Q_PROPERTY(QColor background READ Background NOTIFY Changed)
    Q_PROPERTY(QColor foreground READ Foreground NOTIFY Changed)
    Q_PROPERTY(QColor surface READ Surface NOTIFY Changed)
    Q_PROPERTY(QColor border READ Border NOTIFY Changed)
    Q_PROPERTY(QColor muted READ Muted NOTIFY Changed)
    Q_PROPERTY(QColor faint READ Faint NOTIFY Changed)
    Q_PROPERTY(QColor red READ Red NOTIFY Changed)
    Q_PROPERTY(QColor yellow READ Yellow NOTIFY Changed)
    Q_PROPERTY(QColor green READ Green NOTIFY Changed)
    Q_PROPERTY(QColor blue READ Blue NOTIFY Changed)
    Q_PROPERTY(QColor magenta READ Magenta NOTIFY Changed)
    Q_PROPERTY(QColor cyan READ Cyan NOTIFY Changed)
    Q_PROPERTY(bool light READ Light NOTIFY Changed)
    Q_PROPERTY(int radius READ Radius NOTIFY Changed)
    Q_PROPERTY(double textScale READ TextScale NOTIFY Changed)

  public:
    struct Palette
    {
        QHash<QString, QColor> colors;
        bool light = false;
        // Whether the file says light or dark, by a mode or a background; if not, the desktop does.
        bool hasMode = false;
    };

    // Tests pass a temp theme directory, a fake hyprctl and their own event socket, leave the
    // desktop's settings out, and pass their own colors file, or none.
    explicit Theme(QObject *parent = nullptr, const QString &themeDirectory = {}, const QString &hyprctl = {},
                   const QString &hyprlandEvents = {}, bool followDesktopSettings = true,
                   const QString &userColors = {});
    ~Theme() override;

    QColor Accent() const;
    QColor AccentForeground() const;
    QColor Background() const;
    QColor Foreground() const;
    // A panel raised slightly from the background, and the line around it.
    QColor Surface() const;
    QColor Border() const;
    // Secondary text, and text quieter still (leading zero bits).
    QColor Muted() const;
    QColor Faint() const;
    QColor Red() const;
    QColor Yellow() const;
    QColor Green() const;
    QColor Blue() const;
    QColor Magenta() const;
    QColor Cyan() const;
    bool Light() const;
    int Radius() const;
    double TextScale() const;

    // Every `key = "#rrggbb"` in a colors.toml, quoted or bare, with or without a trailing comment,
    // and whether the theme is light, decided the way Omarchy decides it.
    static Palette ReadThemeColors(const QString &path);
    // The accent of an Ubuntu Yaru theme, by GNOME's theme name ("Yaru-blue-dark"); invalid for
    // a theme that isn't Yaru's.
    static QColor YaruAccent(const QString &themeName);

  signals:
    void Changed();

  private slots:
    void OnSettingChanged(const QString &group, const QString &key, const QDBusVariant &value);

  private:
    QColor Color(const QString &key) const;
    void ReloadTheme();
    void RefreshRounding();
    void ReadDesktopSetting(const QString &group, const QString &key);
    void ApplyDesktopSetting(const QString &group, const QString &key, const QVariant &value);

    QString directory_;
    QString userColors_;
    QHash<QString, QColor> colors_;
    bool hasOmarchyTheme_ = false;
    bool light_ = false;
    // Whether light or dark is the desktop's to say: without Omarchy, and with no colors file that
    // says.
    bool followsDesktopLight_ = true;
    // Ubuntu's accent, from its Yaru theme; invalid when it isn't known.
    QColor desktopAccent_;
    bool desktopPrefersLight_ = false;
    double textScale_ = 1.0;

    QFileSystemWatcher watcher_;
    QTimer debounce_;

    QString hyprctl_;
    int radius_ = 0;
    bool roundingAgain_ = false;
    QProcess roundingProcess_;
    QTimer roundingTimeout_;
    QLocalSocket events_;
    QTimer reconnect_;
};
