#pragma once
#include <QByteArray>
#include <QColor>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QTimer>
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
