#pragma once
#include <QString>
#include <QStringList>

// Настройки labwc: environment (XKB, курсор) и rc.xml (повтор клавиш,
// libinput, серверные заголовки окон). Файлы пользователя обновляются
// неразрушающе, с сохранением чужих переменных и правил.
class LabwcConfig
{
public:
    struct EnvConfig {
        QStringList layouts;
        QString toggleShortcut;
        QString cursorTheme;
        int cursorSize = 24;
    };

    struct RcConfig {
        int repeatDelay = 400;
        int repeatRate = 25;
        double pointerSpeed = 0.0;
        bool naturalScroll = false;
        bool tapToClick = true;
        bool windowDecorations = true;
    };

    static EnvConfig parseEnvironmentText(const QString &text);
    static QString updateEnvironmentText(const QString &existing,
                                         const QStringList &layouts,
                                         const QString &shortcutId,
                                         const QString &cursorTheme = QString(),
                                         int cursorSize = 0);
    static RcConfig parseRcXmlText(const QString &xml);
    static QString updateRcXmlText(const QString &existingXml,
                                   int repeatDelay,
                                   int repeatRate,
                                   double pointerSpeed,
                                   bool naturalScroll,
                                   bool tapToClick,
                                   bool windowDecorations = true);
    static QString migrateMissingKeybinds(const QString &userXml, const QString &systemXml);
    static QString migrateMissingSections(const QString &userXml, const QString &systemXml);
    static bool migrateUserRcXml(const QString &userDir, const QString &systemDir);
    static bool ensureUserConfigDir(const QString &userDir, const QString &systemDir);
    static QStringList discoverCursorThemes(const QStringList &searchDirs = {});
};
