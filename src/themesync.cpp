#include "themesync.h"
#include "toplevels.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

constexpr auto kStartMarker = "/* TESSERA-METRO-START */";
constexpr auto kEndMarker = "/* TESSERA-METRO-END */";

void runGsettings(const QString &key, const QString &value)
{
    QProcess::startDetached(QStringLiteral("gsettings"),
                            { QStringLiteral("set"), QStringLiteral("org.gnome.desktop.interface"), key, value });
}

} // namespace

ThemeSync::ThemeSync(QObject *parent)
    : QObject(parent)
{
}

QString ThemeSync::nearestAdwaitaAccent(const QColor &color)
{
    if (!color.isValid()) return QStringLiteral("blue");
    if (color.hslSaturationF() < 0.20) return QStringLiteral("slate");

    const float hue = color.hslHueF() * 360.0f;
    if (hue < 0.0f) return QStringLiteral("slate");
    if (hue < 15.0f || hue >= 345.0f) return QStringLiteral("red");
    if (hue < 42.0f) return QStringLiteral("orange");
    if (hue < 70.0f) return QStringLiteral("yellow");
    if (hue < 160.0f) return QStringLiteral("green");
    if (hue < 195.0f) return QStringLiteral("teal");
    if (hue < 245.0f) return QStringLiteral("blue");
    if (hue < 295.0f) return QStringLiteral("purple");
    return QStringLiteral("pink");
}

QString ThemeSync::resolveGtkTheme(const QStringList &themeDirs)
{
    QStringList dirs = themeDirs;
    if (dirs.isEmpty()) {
        const QString home = QDir::homePath();
        dirs = {
            QStringLiteral("/usr/share/themes"),
            home + QStringLiteral("/.local/share/themes"),
            home + QStringLiteral("/.themes")
        };
    }
    for (const QString &dir : dirs) {
        if (QFileInfo::exists(dir + QStringLiteral("/adw-gtk3-dark")))
            return QStringLiteral("adw-gtk3-dark");
    }
    return QStringLiteral("Adwaita-dark");
}

QString ThemeSync::renderGtk3MetroCss(const QColor &accent, const QColor &bg)
{
    const QColor safeAccent = accent.isValid() ? accent : QColor(QStringLiteral("#1BA1E2"));
    const QString hex = safeAccent.name(QColor::HexRgb);
    Q_UNUSED(bg);

    return QStringLiteral(
        "%1\n"
        "@define-color accent_color %2;\n"
        "@define-color accent_bg_color %2;\n"
        "@define-color accent_fg_color #ffffff;\n"
        "@define-color theme_selected_bg_color %2;\n"
        "@define-color theme_selected_fg_color #ffffff;\n"
        "\n"
        "window, dialog, popover, headerbar, button, entry, combobox, menu, menuitem,\n"
        "notebook tab, switch, scale slider, scrollbar slider {\n"
        "    border-radius: 0px;\n"
        "}\n"
        "\n"
        "headerbar {\n"
        "    background-image: none;\n"
        "    box-shadow: none;\n"
        "}\n"
        "%3\n")
        .arg(QLatin1String(kStartMarker), hex, QLatin1String(kEndMarker));
}

QString ThemeSync::upsertGtkCssBlock(const QString &existingCss, const QString &metroBlock)
{
    const QString trimmedBlock = metroBlock.trimmed() + QLatin1Char('\n');
    const QString stripped = removeGtkCssBlock(existingCss);
    if (stripped.trimmed().isEmpty())
        return trimmedBlock;

    QString out = stripped;
    if (!out.endsWith(QLatin1Char('\n')))
        out.append(QLatin1Char('\n'));
    out.append(QLatin1Char('\n'));
    out.append(trimmedBlock);
    return out;
}

QString ThemeSync::removeGtkCssBlock(const QString &existingCss)
{
    const QRegularExpression re(QStringLiteral(
        "(?:\\r?\\n)*"
        "/\\* TESSERA-METRO-START \\*/[\\s\\S]*?/\\* TESSERA-METRO-END \\*/"
        "(?:\\r?\\n)*"));
    QString out = existingCss;
    if (!re.match(out).hasMatch())
        return existingCss;
    out.replace(re, QStringLiteral("\n"));
    while (out.startsWith(QLatin1Char('\n')))
        out.remove(0, 1);
    if (!out.isEmpty() && !out.endsWith(QLatin1Char('\n')))
        out.append(QLatin1Char('\n'));
    return out;
}

bool ThemeSync::syncGtk3CssFile(const QString &gtkCssPath,
                                bool enabled,
                                const QColor &accent,
                                const QColor &bg)
{
    QFileInfo fi(gtkCssPath);
    if (!enabled && !fi.exists())
        return true;

    if (enabled && !fi.dir().mkpath(QStringLiteral(".")))
        return false;

    QString existing;
    if (fi.exists()) {
        QFile f(gtkCssPath);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return false;
        existing = QString::fromUtf8(f.readAll());
    }

    const QString target = enabled
        ? upsertGtkCssBlock(existing, renderGtk3MetroCss(accent, bg))
        : removeGtkCssBlock(existing);

    if (target == existing)
        return true;

    QSaveFile sf(gtkCssPath);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    sf.write(target.toUtf8());
    return sf.commit();
}

void ThemeSync::sync(bool enabled,
                     const QColor &accent,
                     const QColor &bg,
                     const QString &cursorTheme,
                     int cursorSize)
{
    // Никогда не перезаписываем настройки GTK/gsettings вне сеанса Tessera
    if (!Toplevels::isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP")))
        return;

    const QString cfgDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    if (!cfgDir.isEmpty())
        syncGtk3CssFile(cfgDir + QStringLiteral("/gtk-3.0/gtk.css"), enabled, accent, bg);

    if (!enabled || qEnvironmentVariableIsSet("TESSERA_DISABLE_GSETTINGS"))
        return;
    if (qGuiApp && QGuiApplication::platformName().compare(QLatin1String("offscreen"), Qt::CaseInsensitive) == 0)
        return;
    if (QStandardPaths::findExecutable(QStringLiteral("gsettings")).isEmpty())
        return;

    runGsettings(QStringLiteral("color-scheme"), QStringLiteral("prefer-dark"));
    runGsettings(QStringLiteral("accent-color"), nearestAdwaitaAccent(accent));
    runGsettings(QStringLiteral("gtk-theme"), resolveGtkTheme());
    runGsettings(QStringLiteral("font-name"), QStringLiteral("Open Sans 10"));
    if (!cursorTheme.trimmed().isEmpty())
        runGsettings(QStringLiteral("cursor-theme"), cursorTheme.trimmed());
    runGsettings(QStringLiteral("cursor-size"), QString::number(qBound(16, cursorSize, 64)));
}
