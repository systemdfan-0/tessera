#include "defaultapps.h"

#include <QCoreApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // Набор категорий и MIME-типы для xdg-mime
    CHECK((DefaultApps::defaultCategories() == QStringList{
        QStringLiteral("browser"), QStringLiteral("filemanager"), QStringLiteral("mail"),
        QStringLiteral("image"), QStringLiteral("video"), QStringLiteral("music"),
        QStringLiteral("text") }));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("browser")) == QStringLiteral("x-scheme-handler/http"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("filemanager")) == QStringLiteral("inode/directory"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("mail")) == QStringLiteral("x-scheme-handler/mailto"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("image")) == QStringLiteral("image/png"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("video")) == QStringLiteral("video/mp4"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("music")) == QStringLiteral("audio/mpeg"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("text")) == QStringLiteral("text/plain"));
    CHECK(DefaultApps::mimeForCategory(QStringLiteral("unknown")).isEmpty());

    // Вывод `xdg-mime query default`: имя .desktop без расширения либо пусто
    CHECK(DefaultApps::normalizeDefault(QStringLiteral("firefox.desktop\n")) == QStringLiteral("firefox"));
    CHECK(DefaultApps::normalizeDefault(QStringLiteral("  org.gnome.Nautilus.desktop  ")) == QStringLiteral("org.gnome.Nautilus"));
    CHECK(DefaultApps::normalizeDefault(QStringLiteral("No default")).isEmpty());
    CHECK(DefaultApps::normalizeDefault(QStringLiteral("")).isEmpty());
    CHECK(DefaultApps::normalizeDefault(QStringLiteral("   \n")).isEmpty());
    CHECK(DefaultApps::normalizeDefault(QStringLiteral("vlc\n")) == QStringLiteral("vlc"));

    return 0;
}
