#pragma once
#include <QByteArray>
#include <QColor>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <functional>
#include "singleton.h"

class VirtualKeyboardManager;
class VirtualKeyboardDevice;
class WayfireIpc;
struct wl_keyboard;

// Настройки клавиатуры, мыши/тачпада, композитора и анимаций для сеанса Tessera (Wayfire и labwc).
// Для Wayfire обновляет ~/.config/tessera/wayfire.ini ([input]/[tessera-decor]/[animate]),
// для labwc — ~/.config/tessera/labwc/{environment,rc.xml} + `labwc --reconfigure`.
class InputSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList layouts READ layouts NOTIFY changed)
    Q_PROPERTY(QString toggleShortcut READ toggleShortcut NOTIFY changed)
    Q_PROPERTY(int repeatDelay READ repeatDelay NOTIFY changed)
    Q_PROPERTY(int repeatRate READ repeatRate NOTIFY changed)
    Q_PROPERTY(double pointerSpeed READ pointerSpeed NOTIFY changed)
    Q_PROPERTY(bool naturalScroll READ naturalScroll NOTIFY changed)
    Q_PROPERTY(QString pointerDevice READ pointerDevice NOTIFY changed)
    Q_PROPERTY(bool tapToClick READ tapToClick NOTIFY changed)
    Q_PROPERTY(bool windowDecorations READ windowDecorations NOTIFY changed)
    Q_PROPERTY(QString cursorTheme READ cursorTheme NOTIFY changed)
    Q_PROPERTY(int cursorSize READ cursorSize NOTIFY changed)
    Q_PROPERTY(QStringList availableCursorThemes READ availableCursorThemes CONSTANT)
    Q_PROPERTY(QString activeCompositor READ activeCompositor CONSTANT)
    Q_PROPERTY(QString preferredCompositor READ preferredCompositor NOTIFY changed)
    Q_PROPERTY(QString windowAnimations READ windowAnimations NOTIFY changed)
    Q_PROPERTY(int currentLayoutIndex READ currentLayoutIndex NOTIFY layoutChanged)
    Q_PROPERTY(QString currentLayoutCode READ currentLayoutCode NOTIFY layoutChanged)
    Q_PROPERTY(QString currentLayoutName READ currentLayoutName NOTIFY layoutChanged)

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

    struct WayfireConfig {
        EnvConfig env;
        RcConfig rc;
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
    enum class WayfireMigrationAction {
        Unchanged, // версия пользовательского файла не меньше системной
        Seeded,    // пользовательского файла не было — скопирован шаблон
        Migrated,  // старый файл сохранён в .bak-<версия>, ключи перенесены
        Repaired,  // файл был нерабочим — сохранён в .broken, взят шаблон
        Failed     // миграция невозможна (системный шаблон/запись и т. п.)
    };

    struct WayfireMigrationResult {
        WayfireMigrationAction action = WayfireMigrationAction::Failed;
        int oldVersion = 0;
        int newVersion = 0;
        QString backupPath;
        QString error;
        bool ok() const { return action != WayfireMigrationAction::Failed; }
    };

    TESSERA_SINGLETON(InputSettings)
    explicit InputSettings(QObject *parent = nullptr);
    ~InputSettings() override;

    QStringList layouts() const { return m_layouts; }
    QString toggleShortcut() const { return m_toggleShortcut; }
    int repeatDelay() const { return m_repeatDelay; }
    int repeatRate() const { return m_repeatRate; }
    double pointerSpeed() const { return m_pointerSpeed; }
    bool naturalScroll() const { return m_naturalScroll; }
    QString pointerDevice() const { return m_pointerDevice; }
    bool tapToClick() const { return m_tapToClick; }
    bool windowDecorations() const { return m_windowDecorations; }
    QString cursorTheme() const { return m_cursorTheme; }
    int cursorSize() const { return m_cursorSize; }
    QStringList availableCursorThemes() const { return m_availableCursorThemes; }
    QString activeCompositor() const;
    QString preferredCompositor() const { return m_preferredCompositor; }
    QString windowAnimations() const { return m_windowAnimations; }
    int currentLayoutIndex() const { return m_currentLayoutIndex; }
    QString currentLayoutCode() const;
    QString currentLayoutName() const { return m_currentLayoutName; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void toggleLayout(const QString &code);
    Q_INVOKABLE void setLayouts(const QStringList &layouts);
    Q_INVOKABLE void setToggleShortcut(const QString &shortcutId);
    Q_INVOKABLE void setRepeatDelay(int ms);
    Q_INVOKABLE void setRepeatRate(int cps);
    Q_INVOKABLE void setPointerSpeed(double speed);
    Q_INVOKABLE void setNaturalScroll(bool on);
    Q_INVOKABLE void setPointerDevice(const QString &device);
    Q_INVOKABLE void setTapToClick(bool on);
    Q_INVOKABLE void setWindowDecorations(bool on);
    Q_INVOKABLE void setCursorTheme(const QString &theme);
    Q_INVOKABLE void setCursorSize(int size);
    Q_INVOKABLE void setPreferredCompositor(const QString &comp);
    Q_INVOKABLE void setWindowAnimations(const QString &mode);
    Q_INVOKABLE void exitSession();
    Q_INVOKABLE void nextLayout();
    // Обновляет цвета [tessera-decor] под акцент Tessera (только Wayfire).
    Q_INVOKABLE void syncWayfireDecor(const QColor &accent);

    // Чистые функции для модульных тестов
    static QString detectActiveCompositor(const QString &tesseraCompEnv,
                                          const QString &wayfireCfgEnv,
                                          const QString &wayfireSocketEnv,
                                          const QString &labwcPidEnv);
    static QString layoutShortLabel(const QString &code);
    static QString grpOptionForShortcut(const QString &shortcutId);
    // Набор grp:*-опций для Wayfire: win_space переезжает в биндинг [command],
    // иначе XKB и одиночный <super> конфликтуют.
    static QString wayfireXkbGrpOptions(const QString &shortcutId);
    static bool shortcutUsesWinSpace(const QString &shortcutId);
    static QString shortcutFromGrpOptions(const QString &options);
    static QStringList discoverCursorThemes(const QStringList &searchDirs = {});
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
    static WayfireConfig parseWayfireIniText(const QString &ini);
    static QString updateWayfireIniSection(const QString &existingIni,
                                           const QString &section,
                                           const QList<QPair<QString, QString>> &updates);
    static QString updateWayfireIniText(const QString &existingIni,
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
    static bool ensureUserWayfireIni(const QString &userIniPath, const QString &systemIniPath);
    static bool wayfireIniUsable(const QString &ini);

    // Откат на встроенный decoration, если libtessera-decor.so не установлен.
    // exists() внедряется в тестах, чтобы не зависеть от машины.
    using FileExistsFn = std::function<bool(const QString &)>;
    static bool tesseraDecorPluginInstalled(const FileExistsFn &exists = {});
    // Откат на штатные плагины: и tessera-decor → decoration, и без
    // tessera-snap — Super+стрелки обратно в [grid]/[wm-actions].
    static QString applyDecorFallback(const QString &ini, const FileExistsFn &exists = {});
    static bool tesseraSnapPluginInstalled(const FileExistsFn &exists = {});
    static QString applySnapFallback(const QString &ini, const FileExistsFn &exists = {});
    // Секция, в которую пишется ignore_views: tessera-decor или decoration.
    static QString wayfireDecorSection(const QString &ini);
    // Синхронизация accent_color/active_color в [tessera-decor] пользователя.
    static bool syncWayfireDecorIni(const QString &iniPath, const QColor &accent);

    // Версионированная миграция пользовательского wayfire.ini.
    // Единственный список пользовательских ключей: ровно то, что пишет
    // updateWayfireIniText (InputSettings). Системный шаблон обновляется,
    // пользовательские значения этих ключей переносятся на новую версию.
    static int wayfireConfigVersion(const QString &ini);
    static QList<QPair<QString, QString>> managedWayfireKeys();
    static QString rebaseWayfireIni(const QString &userIni, const QString &systemIni,
                                    const FileExistsFn &exists = {});
    static WayfireMigrationResult migrateUserWayfireIni(const QString &userIniPath,
                                                        const QString &systemIniPath,
                                                        const FileExistsFn &exists = {});

    static QString userConfigDir();
    static QString systemConfigDir();
    static QString userWayfireIniPath();
    static QString systemWayfireIniPath();
    static QString userCompositorFile();

    // Вызывается из C-коллбэка wl_keyboard
    void onWaylandKeymap(uint format, int fd, uint size);
    void onWaylandModifiers(uint group);

signals:
    void changed();
    void layoutChanged();

private:
    void scheduleSave();
    void applyAndSave();
    void ensureWaylandKeyboard();
    void resetVirtualKeyboard();
    void ensureWayfireIpc();
    void onWayfireKeyboardState(int layoutIndex, const QString &layout,
                                const QStringList &possibleLayouts);

    QStringList m_layouts{ QStringLiteral("us"), QStringLiteral("ru") };
    QString m_toggleShortcut = QStringLiteral("alt_shift");
    int m_repeatDelay = 400;
    int m_repeatRate = 25;
    double m_pointerSpeed = 0.0;
    bool m_naturalScroll = false;
    QString m_pointerDevice = QStringLiteral("touchpad");
    double m_mousePointerSpeed = 0.0;
    double m_touchpadPointerSpeed = 0.0;
    bool m_mouseNaturalScroll = false;
    bool m_touchpadNaturalScroll = false;
    bool m_tapToClick = true;
    bool m_windowDecorations = true;
    QString m_cursorTheme;
    int m_cursorSize = 24;
    QStringList m_availableCursorThemes;
    QString m_preferredCompositor = QStringLiteral("wayfire");
    QString m_windowAnimations = QStringLiteral("normal");
    int m_currentLayoutIndex = 0;
    QString m_currentLayoutName;

    QTimer m_saveTimer;
    bool m_reconfigureEnabled = true;

    wl_keyboard *m_wlKeyboard = nullptr;
    WayfireIpc *m_wayfireIpc = nullptr;
    VirtualKeyboardManager *m_vkbManager = nullptr;
    VirtualKeyboardDevice *m_vkbDevice = nullptr;
    QByteArray m_keymapData;
    uint m_keymapFormat = 0;
    bool m_vkbKeymapSent = false;
};
