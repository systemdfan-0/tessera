#include "keyboardlayouts.h"

#include <QStringList>

namespace KeyboardLayouts {

QString layoutShortLabel(const QString &code)
{
    const QString c = code.trimmed().toLower();
    if (c == QLatin1String("us") || c == QLatin1String("gb") || c == QLatin1String("en")
        || c == QLatin1String("english") || c.startsWith(QLatin1String("english")))
        return QStringLiteral("EN");
    if (c == QLatin1String("ua") || c == QLatin1String("ukrainian")
        || c.startsWith(QLatin1String("ukrain")))
        return QStringLiteral("UK");
    if (c == QLatin1String("russian") || c.startsWith(QLatin1String("russian")))
        return QStringLiteral("RU");
    if (c == QLatin1String("german") || c.startsWith(QLatin1String("german")))
        return QStringLiteral("DE");
    if (c == QLatin1String("french") || c.startsWith(QLatin1String("french")))
        return QStringLiteral("FR");
    if (c == QLatin1String("spanish") || c.startsWith(QLatin1String("spanish")))
        return QStringLiteral("ES");
    return c.left(2).toUpper();
}

QString grpOptionForShortcut(const QString &shortcutId)
{
    if (shortcutId == QLatin1String("win_space"))
        return QStringLiteral("grp:win_space_toggle");
    if (shortcutId == QLatin1String("ctrl_shift"))
        return QStringLiteral("grp:ctrl_shift_toggle");
    if (shortcutId == QLatin1String("alt_shift+win_space"))
        return QStringLiteral("grp:alt_shift_toggle,grp:win_space_toggle");
    return QStringLiteral("grp:alt_shift_toggle");
}

bool shortcutUsesWinSpace(const QString &shortcutId)
{
    return shortcutId == QLatin1String("win_space")
        || shortcutId == QLatin1String("alt_shift+win_space");
}

QString wayfireXkbGrpOptions(const QString &shortcutId)
{
    // Super+Space в Wayfire обрабатывается биндингом [command] -> IPC:
    // XKB-опция grp:win_space_toggle вместе с одиночным <super> (Пуск)
    // приводила к тому, что смена раскладки и открытие Пуска конкурировали.
    if (shortcutId == QLatin1String("win_space"))
        return QString();
    if (shortcutId == QLatin1String("ctrl_shift"))
        return QStringLiteral("grp:ctrl_shift_toggle");
    return QStringLiteral("grp:alt_shift_toggle");
}

QString shortcutFromGrpOptions(const QString &options)
{
    bool hasAltShift = false;
    bool hasWinSpace = false;
    bool hasCtrlShift = false;
    for (const QString &part : options.split(',', Qt::SkipEmptyParts)) {
        const QString p = part.trimmed();
        if (p == QLatin1String("grp:alt_shift_toggle")) hasAltShift = true;
        else if (p == QLatin1String("grp:win_space_toggle")) hasWinSpace = true;
        else if (p == QLatin1String("grp:ctrl_shift_toggle")) hasCtrlShift = true;
    }
    if (hasAltShift && hasWinSpace) return QStringLiteral("alt_shift+win_space");
    if (hasWinSpace) return QStringLiteral("win_space");
    if (hasCtrlShift) return QStringLiteral("ctrl_shift");
    return QStringLiteral("alt_shift");
}

} // namespace KeyboardLayouts
