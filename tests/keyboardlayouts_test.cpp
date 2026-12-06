#include "keyboardlayouts.h"

#include <QCoreApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // Короткие подписи для индикатора панели задач
    CHECK(KeyboardLayouts::layoutShortLabel(QStringLiteral("us")) == QStringLiteral("EN"));
    CHECK(KeyboardLayouts::layoutShortLabel(QStringLiteral("ru")) == QStringLiteral("RU"));
    CHECK(KeyboardLayouts::layoutShortLabel(QStringLiteral("ua")) == QStringLiteral("UK"));
    CHECK(KeyboardLayouts::layoutShortLabel(QStringLiteral("de")) == QStringLiteral("DE"));
    CHECK(KeyboardLayouts::layoutShortLabel(QStringLiteral("Russian")) == QStringLiteral("RU"));
    CHECK(KeyboardLayouts::layoutShortLabel(QStringLiteral("English (US)")) == QStringLiteral("EN"));
    CHECK(KeyboardLayouts::wayfireXkbGrpOptions(QStringLiteral("alt_shift+win_space"))
          == QStringLiteral("grp:alt_shift_toggle"));
    CHECK(KeyboardLayouts::wayfireXkbGrpOptions(QStringLiteral("win_space")).isEmpty());
    CHECK(KeyboardLayouts::wayfireXkbGrpOptions(QStringLiteral("ctrl_shift"))
          == QStringLiteral("grp:ctrl_shift_toggle"));
    CHECK(KeyboardLayouts::shortcutUsesWinSpace(QStringLiteral("alt_shift+win_space")));
    CHECK(!KeyboardLayouts::shortcutUsesWinSpace(QStringLiteral("alt_shift")));

    // grp:*-опции: разбор сочетания и обратное преобразование
    CHECK(KeyboardLayouts::grpOptionForShortcut(QStringLiteral("ctrl_shift"))
          == QStringLiteral("grp:ctrl_shift_toggle"));
    CHECK(KeyboardLayouts::grpOptionForShortcut(QStringLiteral("win_space"))
          == QStringLiteral("grp:win_space_toggle"));
    CHECK(KeyboardLayouts::shortcutFromGrpOptions(
              QStringLiteral("caps:escape,grp:alt_shift_toggle,grp:win_space_toggle"))
          == QStringLiteral("alt_shift+win_space"));
    CHECK(KeyboardLayouts::shortcutFromGrpOptions(QStringLiteral("grp:ctrl_shift_toggle"))
          == QStringLiteral("ctrl_shift"));
    CHECK(KeyboardLayouts::shortcutFromGrpOptions(QStringLiteral("grp:win_space_toggle"))
          == QStringLiteral("win_space"));
    CHECK(KeyboardLayouts::shortcutFromGrpOptions(QString())
          == QStringLiteral("alt_shift"));

    return 0;
}
