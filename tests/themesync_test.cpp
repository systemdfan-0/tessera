#include "themesync.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    // Сопоставление акцентов Metro с палитрой libadwaita (9 цветов)
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#1BA1E2")) == QStringLiteral("blue"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#00ABA9")) == QStringLiteral("teal"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#60A917")) == QStringLiteral("green"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#E3C800")) == QStringLiteral("yellow"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#FA6800")) == QStringLiteral("orange"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#E51400")) == QStringLiteral("red"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#D80073")) == QStringLiteral("pink"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#6A00FF")) == QStringLiteral("purple"));
    CHECK(ThemeSync::nearestAdwaitaAccent(QColor("#647687")) == QStringLiteral("slate"));

    // Определение adw-gtk3-dark vs Adwaita-dark
    QTemporaryDir themeDir;
    CHECK(themeDir.isValid());
    CHECK(ThemeSync::resolveGtkTheme({ themeDir.path() }) == QStringLiteral("Adwaita-dark"));
    QDir().mkpath(themeDir.filePath(QStringLiteral("adw-gtk3-dark")));
    CHECK(ThemeSync::resolveGtkTheme({ themeDir.path() }) == QStringLiteral("adw-gtk3-dark"));

    // Маркерный блок в ~/.config/gtk-3.0/gtk.css с сохранением пользовательского CSS
    QTemporaryDir cfgDir;
    CHECK(cfgDir.isValid());
    const QString cssPath = cfgDir.filePath(QStringLiteral("gtk-3.0/gtk.css"));
    QDir().mkpath(cfgDir.filePath(QStringLiteral("gtk-3.0")));
    const QString userHeader = QStringLiteral("/* Пользовательский стиль */\nlabel { color: #eeeeee; }\n");
    {
        QFile f(cssPath);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write(userHeader.toUtf8());
    }

    CHECK(ThemeSync::syncGtk3CssFile(cssPath, true, QColor("#FA6800"), QColor("#121212")));
    QString content;
    {
        QFile f(cssPath);
        CHECK(f.open(QIODevice::ReadOnly | QIODevice::Text));
        content = QString::fromUtf8(f.readAll());
    }
    CHECK(content.contains(QStringLiteral("label { color: #eeeeee; }")));
    CHECK(content.contains(QStringLiteral("/* TESSERA-METRO-START */")));
    CHECK(content.contains(QStringLiteral("@define-color accent_color #fa6800;")));
    CHECK(content.contains(QStringLiteral("border-radius: 0px;")));
    CHECK(content.contains(QStringLiteral("/* TESSERA-METRO-END */")));

    // Повторное обновление меняет цвет без дублирования маркеров
    CHECK(ThemeSync::syncGtk3CssFile(cssPath, true, QColor("#1BA1E2"), QColor("#121212")));
    {
        QFile f(cssPath);
        CHECK(f.open(QIODevice::ReadOnly | QIODevice::Text));
        content = QString::fromUtf8(f.readAll());
    }
    CHECK(content.count(QStringLiteral("TESSERA-METRO-START")) == 1);
    CHECK(content.contains(QStringLiteral("@define-color accent_color #1ba1e2;")));
    CHECK(!content.contains(QStringLiteral("#fa6800")));

    // Отключение удаляет только наш маркерный блок
    CHECK(ThemeSync::syncGtk3CssFile(cssPath, false, QColor("#1BA1E2"), QColor("#121212")));
    {
        QFile f(cssPath);
        CHECK(f.open(QIODevice::ReadOnly | QIODevice::Text));
        content = QString::fromUtf8(f.readAll());
    }
    CHECK(content.contains(QStringLiteral("label { color: #eeeeee; }")));
    CHECK(!content.contains(QStringLiteral("TESSERA-METRO-START")));
    CHECK(!content.contains(QStringLiteral("border-radius: 0px;")));

    return 0;
}
