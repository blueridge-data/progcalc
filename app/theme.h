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
// The palette is one of progcalc's themes, chosen in the window, or System. Themes are colors.toml
// files in Omarchy's format: built in, installed in $XDG_DATA_DIRS/progcalc/themes, or the user's
// own in ~/.local/share/progcalc/themes, a later one taking the place of an earlier of the same
// name. System, the default, follows the current Omarchy theme on Omarchy; elsewhere, such as GNOME
// on Ubuntu, a built-in palette follows the desktop's light or dark preference and Ubuntu's accent.
//
// The rounding comes from Hyprland, and the text size follows GNOME's text scaling factor, which
// Omarchy also sets.
class Theme : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor accent READ Accent NOTIFY Changed)
    Q_PROPERTY(QColor accentForeground READ AccentForeground NOTIFY Changed)
    Q_PROPERTY(QColor mode READ Mode NOTIFY Changed)
    Q_PROPERTY(QColor modeForeground READ ModeForeground NOTIFY Changed)
    Q_PROPERTY(QColor setBits READ SetBits NOTIFY Changed)
    Q_PROPERTY(QColor operators READ Operators NOTIFY Changed)
    Q_PROPERTY(QColor variables READ Variables NOTIFY Changed)
    Q_PROPERTY(QColor negative READ Negative NOTIFY Changed)
    Q_PROPERTY(QColor activeBase READ ActiveBase NOTIFY Changed)
    Q_PROPERTY(QColor background READ Background NOTIFY Changed)
    Q_PROPERTY(QColor foreground READ Foreground NOTIFY Changed)
    Q_PROPERTY(QColor surface READ Surface NOTIFY Changed)
    Q_PROPERTY(QColor border READ Border NOTIFY Changed)
    Q_PROPERTY(QColor muted READ Muted NOTIFY Changed)
    Q_PROPERTY(QColor faint READ Faint NOTIFY Changed)
    Q_PROPERTY(QColor selection READ Selection NOTIFY Changed)
    Q_PROPERTY(QColor red READ Red NOTIFY Changed)
    Q_PROPERTY(QColor yellow READ Yellow NOTIFY Changed)
    Q_PROPERTY(QColor green READ Green NOTIFY Changed)
    Q_PROPERTY(QColor blue READ Blue NOTIFY Changed)
    Q_PROPERTY(QColor magenta READ Magenta NOTIFY Changed)
    Q_PROPERTY(QColor cyan READ Cyan NOTIFY Changed)
    Q_PROPERTY(bool light READ Light NOTIFY Changed)
    // The chosen theme's file name without .toml, or empty for System; and its name to show.
    Q_PROPERTY(QString selected READ Selected WRITE SetSelected NOTIFY Changed)
    Q_PROPERTY(QString name READ Name NOTIFY Changed)
    Q_PROPERTY(QStringList themes READ Themes NOTIFY Changed)
    Q_PROPERTY(int radius READ Radius NOTIFY Changed)
    Q_PROPERTY(double textScale READ TextScale NOTIFY Changed)

  public:
    struct Palette
    {
        QHash<QString, QColor> colors;
        bool light = false;
        // Whether the file says light or dark, by a mode or a background; if not, the desktop does.
        bool hasMode = false;
        // Its name = "..." line, if it has one.
        QString name;
    };

    // Tests pass a temp Omarchy theme directory, a fake hyprctl and their own event socket, leave
    // the desktop's settings out, and pass their own folder of user themes, or none.
    explicit Theme(QObject *parent = nullptr, const QString &themeDirectory = {}, const QString &hyprctl = {},
                   const QString &hyprlandEvents = {}, bool followDesktopSettings = true,
                   const QString &userThemes = {});
    ~Theme() override;

    QColor Accent() const;
    QColor AccentForeground() const;
    // Roles: what parts of the window are drawn in. A theme names each by its role (top_bar,
    // set_bits, operators, variables, negative, active_base); one it leaves out takes a color
    // from its palette (orange, cyan, magenta, yellow, red, green), and top_bar the accent after
    // that.
    //
    // The chosen options in the top bar, and what's written on them.
    QColor Mode() const;
    QColor ModeForeground() const;
    QColor SetBits() const;
    // The operator keys: AND, OR, XOR, NOT and the shifts.
    QColor Operators() const;
    // Variable names, other than ans.
    QColor Variables() const;
    // A negative result: signed with the sign bit set, or a float below zero.
    QColor Negative() const;
    // The marker and label of the base the entry is typed in.
    QColor ActiveBase() const;
    QColor Background() const;
    QColor Foreground() const;
    // A panel raised slightly from the background, and the line around it.
    QColor Surface() const;
    QColor Border() const;
    // Secondary text, and text quieter still (leading zero bits).
    QColor Muted() const;
    QColor Faint() const;
    // Behind selected text and selected bits.
    QColor Selection() const;
    QColor Red() const;
    QColor Yellow() const;
    QColor Green() const;
    QColor Blue() const;
    QColor Magenta() const;
    QColor Cyan() const;
    bool Light() const;
    QString Selected() const;
    // An unknown name is kept, and System used until a theme of that name turns up.
    void SetSelected(const QString &selected);
    QString Name() const;
    // Every theme's file name, in the order of their names; System is not among them.
    QStringList Themes() const;
    // The theme step places on from the current one, System included, wrapping round.
    Q_INVOKABLE QString Neighbour(int step) const;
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
    // The theme's color for the role, or the palette color it falls back to.
    QColor Role(const QString &role, const QString &fallback) const;
    void ReloadTheme();
    void RefreshRounding();
    void ReadDesktopSetting(const QString &group, const QString &key);
    void ApplyDesktopSetting(const QString &group, const QString &key, const QVariant &value);

    struct ThemeFile
    {
        QString id;
        QString name;
        Palette palette;
    };
    void LoadThemes();
    const ThemeFile *FindTheme(const QString &id) const;

    QString directory_;
    // Folders of themes, the built-in ones first, each taking the place of the ones before; and
    // the user's, which is watched.
    QStringList themeFolders_;
    QString userThemes_;
    QList<ThemeFile> themes_;
    QString requested_;
    QString selected_;
    QHash<QString, QColor> colors_;
    // Only System, without Omarchy, takes the desktop's accent.
    bool usesDesktopAccent_ = true;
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
