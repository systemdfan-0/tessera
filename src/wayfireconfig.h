#pragma once
#include <QColor>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <functional>
#include "labwcconfig.h"

// Конфиг Wayfire (~/.config/tessera/wayfire.ini): разбор, неразрушающее
// обновление секций, откат Tessera-плагинов на штатные и версионированная
// миграция пользовательского файла на новый системный шаблон.
namespace WayfireConfig {

struct Config {
    LabwcConfig::EnvConfig env;
    LabwcConfig::RcConfig rc;
    QString windowAnimations = QStringLiteral("normal");
    // Мышь и тачпад в Wayfire настраиваются отдельными ключами; храним их порознь,
    // чтобы сохранение одного устройства не затирало настройки другого.
    bool hasMousePointerSpeed = false;
    double mousePointerSpeed = 0.0;
    bool hasTouchpadPointerSpeed = false;
    double touchpadPointerSpeed = 0.0;
    bool hasMouseNaturalScroll = false;
    bool mouseNaturalScroll = false;
    bool hasTouchpadNaturalScroll = false;
    bool touchpadNaturalScroll = false;
};

// Результат версионированной миграции пользовательского wayfire.ini.
enum class MigrationAction {
    Unchanged, // версия пользовательского файла не меньше системной
    Seeded,    // пользовательского файла не было — скопирован шаблон
    Migrated,  // старый файл сохранён в .bak-<версия>, ключи перенесены
    Repaired,  // файл был нерабочим — сохранён в .broken, взят шаблон
    Failed     // миграция невозможна (системный шаблон/запись и т. п.)
};

struct MigrationResult {
    MigrationAction action = MigrationAction::Failed;
    int oldVersion = 0;
    int newVersion = 0;
    QString backupPath;
    QString error;
    bool ok() const { return action != MigrationAction::Failed; }
};

// exists() внедряется в тестах, чтобы не зависеть от машины.
using FileExistsFn = std::function<bool(const QString &)>;

Config parseIniText(const QString &ini);
QString updateIniText(const QString &existingIni,
                      const QStringList &layouts,
                      const QString &shortcutId,
                      int repeatDelay,
                      int repeatRate,
                      double pointerSpeed,
                      bool naturalScroll,
                      bool tapToClick,
                      bool windowDecorations,
                      const QString &cursorTheme,
                      int cursorSize,
                      const QString &windowAnimations,
                      const QString &pointerDevice = QString());
bool iniUsable(const QString &ini);
int configVersion(const QString &ini);

// Откат на встроенный decoration, если libtessera-decor.so не установлен.
bool decorPluginInstalled(const FileExistsFn &exists = {});
// Откат на штатные плагины: и tessera-decor → decoration, и без
// tessera-snap — Super+стрелки обратно в [grid]/[wm-actions].
QString applyDecorFallback(const QString &ini, const FileExistsFn &exists = {});
bool snapPluginInstalled(const FileExistsFn &exists = {});
QString applySnapFallback(const QString &ini, const FileExistsFn &exists = {});
// Секция, в которую пишется ignore_views: tessera-decor или decoration.
QString decorSection(const QString &ini);
// Синхронизация accent_color/active_color в [tessera-decor] пользователя.
bool syncDecorIni(const QString &iniPath, const QColor &accent);

// Единственный список пользовательских ключей: ровно то, что пишет
// updateIniText. Системный шаблон обновляется, значения этих ключей
// переносятся на новую версию.
QList<QPair<QString, QString>> managedKeys();
QString rebaseIni(const QString &userIni, const QString &systemIni,
                  const FileExistsFn &exists = {});
MigrationResult migrateUserIni(const QString &userIniPath,
                               const QString &systemIniPath,
                               const FileExistsFn &exists = {});
bool ensureUserIni(const QString &userIniPath, const QString &systemIniPath);

QString userConfigDir();
QString systemConfigDir();
QString userIniPath();
QString systemIniPath();

} // namespace WayfireConfig
