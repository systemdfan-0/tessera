#include "iconprovider.h"

#include <QDir>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <cmath>

static QIcon findIcon(const QString &id)
{
    if (id.isEmpty()) return QIcon::fromTheme("application-x-executable");
    if (QDir::isAbsolutePath(id)) {
        if (QFile::exists(id)) return QIcon(id);
        return QIcon::fromTheme("application-x-executable");
    }
    QIcon ic = QIcon::fromTheme(id);
    if (ic.isNull()) {
        // старые программы кладут иконку в /usr/share/pixmaps
        for (const char *ext : { ".svg", ".png", ".xpm" }) {
            const QString p = "/usr/share/pixmaps/" + id + ext;
            if (QFile::exists(p)) return QIcon(p);
        }
        ic = QIcon::fromTheme("application-x-executable");
    }
    return ic;
}

IconProvider::IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

QPixmap IconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int s = qMax(16, qMax(requestedSize.width(), requestedSize.height()) > 0 ? qMax(requestedSize.width(), requestedSize.height()) : 64);
    QPixmap pm = findIcon(QUrl::fromPercentEncoding(id.toUtf8())).pixmap(QSize(s, s));
    if (size) *size = pm.size();
    return pm;
}

void Icons::setupTheme()
{
    // Без платформенной темы Qt ищет иконки только в ресурсах — добавляем папки XDG
    QStringList paths = QIcon::themeSearchPaths();
    paths << QDir::homePath() + "/.local/share/icons" << QDir::homePath() + "/.icons";
    QString xdg = qEnvironmentVariable("XDG_DATA_DIRS");
    if (xdg.isEmpty()) xdg = "/usr/local/share:/usr/share";
    for (const QString &d : xdg.split(':', Qt::SkipEmptyParts)) paths << QDir::cleanPath(d) + "/icons";
    paths << "/var/lib/flatpak/exports/share/icons" << QDir::homePath() + "/.local/share/flatpak/exports/share/icons";
    paths.removeDuplicates();
    QIcon::setThemeSearchPaths(paths);
    QIcon::setFallbackThemeName("hicolor");
    QIcon::setFallbackSearchPaths(QIcon::fallbackSearchPaths() << "/usr/share/pixmaps");
    const QString cur = QIcon::themeName();
    if (!cur.isEmpty() && cur != "hicolor") return;

    QString theme;
    // GNOME
    if (!QStandardPaths::findExecutable("gsettings").isEmpty()) {
        QProcess p;
        p.start("gsettings", { "get", "org.gnome.desktop.interface", "icon-theme" });
        if (p.waitForFinished(1500)) theme = QString::fromUtf8(p.readAllStandardOutput()).trimmed().remove('\'');
    }
    // KDE
    if (theme.isEmpty()) {
        QSettings kde(QDir::homePath() + "/.config/kdeglobals", QSettings::IniFormat);
        theme = kde.value("Icons/Theme").toString();
    }
    // GTK settings.ini
    if (theme.isEmpty()) {
        QSettings gtk(QDir::homePath() + "/.config/gtk-3.0/settings.ini", QSettings::IniFormat);
        theme = gtk.value("Settings/gtk-icon-theme-name").toString();
    }
    for (const QString &t : { theme, QStringLiteral("breeze"), QStringLiteral("Papirus"), QStringLiteral("Adwaita") }) {
        if (t.isEmpty()) continue;
        if (QDir("/usr/share/icons/" + t).exists() || QDir(QDir::homePath() + "/.local/share/icons/" + t).exists()) {
            QIcon::setThemeName(t);
            return;
        }
    }
}

QColor Icons::tileColor(const QString &iconName)
{
    const auto it = m_cache.constFind(iconName);
    if (it != m_cache.cend()) return *it;

    const QImage img = findIcon(iconName).pixmap(QSize(32, 32)).toImage().convertToFormat(QImage::Format_ARGB32);
    // Гистограмма оттенков по насыщенным непрозрачным пикселям
    double bins[36] = {};
    double sat[36] = {};
    double total = 0;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = QColor::fromRgba(row[x]);
            if (c.alpha() < 160) continue;
            const double s = c.hsvSaturationF(), v = c.valueF();
            if (s < 0.28 || v < 0.22) continue;
            const int h = c.hsvHue();
            if (h < 0) continue;
            const double w = s * v;
            bins[h / 10] += w;
            sat[h / 10] += s * w;
            total += w;
        }
    }
    QColor out; // невалидный = использовать акцентный цвет
    if (total > 18) {
        int best = 0;
        for (int i = 1; i < 36; ++i) if (bins[i] + bins[(i + 35) % 36] * .5 > bins[best] + bins[(best + 35) % 36] * .5) best = i;
        const double s = qBound(0.45, sat[best] / bins[best], 0.85);
        // Тёмный насыщенный фон, чтобы белая подпись читалась
        const int hue = best * 10 + 5;
        // жёлто-оранжевые при малой яркости становятся грязно-коричневыми — делаем их светлее и сочнее
        const bool warm = hue >= 20 && hue <= 70;
        out = QColor::fromHslF(std::fmod(hue / 360.0, 1.0), warm ? qMax(s, 0.78) : s, warm ? 0.42 : 0.36);
    }
    m_cache.insert(iconName, out);
    return out;
}
