#pragma once
#include <QString>

// Помощники для раскладок клавиатуры и XKB-опций grp:*.
namespace KeyboardLayouts {

QString layoutShortLabel(const QString &code);
QString grpOptionForShortcut(const QString &shortcutId);
bool shortcutUsesWinSpace(const QString &shortcutId);
// Набор grp:*-опций для Wayfire: win_space переезжает в биндинг [command],
// иначе XKB и одиночный <super> конфликтуют.
QString wayfireXkbGrpOptions(const QString &shortcutId);
QString shortcutFromGrpOptions(const QString &options);

} // namespace KeyboardLayouts
