#pragma once
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include "singleton.h"

class VirtualKeyboardManager;
class VirtualKeyboardDevice;
struct wl_keyboard;

// Настройки клавиатуры и мыши/тачпада для сеанса Tessera (labwc) и живой индикатор раскладки.
// При первом изменении инициализирует ~/.config/tessera/labwc из /usr/share/tessera-shell/labwc,
// не перезаписывая существующие файлы пользователя, и вызывает `labwc --reconfigure`.
class InputSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList layouts READ layouts NOTIFY changed)
    Q_PROPERTY(QString toggleShortcut READ toggleShortcut NOTIFY changed)
    Q_PROPERTY(int repeatDelay READ repeatDelay NOTIFY changed)
    Q_PROPERTY(int repeatRate READ repeatRate NOTIFY changed)
    Q_PROPERTY(double pointerSpeed READ pointerSpeed NOTIFY changed)
    Q_PROPERTY(bool naturalScroll READ naturalScroll NOTIFY changed)
    Q_PROPERTY(bool tapToClick READ tapToClick NOTIFY changed)
    Q_PROPERTY(bool windowDecorations READ windowDecorations NOTIFY changed)
    Q_PROPERTY(QString cursorTheme READ cursorTheme NOTIFY changed)
    Q_PROPERTY(int cursorSize READ cursorSize NOTIFY changed)
    Q_PROPERTY(QStringList availableCursorThemes READ availableCursorThemes CONSTANT)
    Q_PROPERTY(int currentLayoutIndex READ currentLayoutIndex NOTIFY layoutChanged)
    Q_PROPERTY(QString currentLayoutCode READ currentLayoutCode NOTIFY layoutChanged)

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

    TESSERA_SINGLETON(InputSettings)
    explicit InputSettings(QObject *parent = nullptr);
    ~InputSettings() override;

    QStringList layouts() const { return m_layouts; }
    QString toggleShortcut() const { return m_toggleShortcut; }
    int repeatDelay() const { return m_repeatDelay; }
    int repeatRate() const { return m_repeatRate; }
    double pointerSpeed() const { return m_pointerSpeed; }
    bool naturalScroll() const { return m_naturalScroll; }
    bool tapToClick() const { return m_tapToClick; }
    bool windowDecorations() const { return m_windowDecorations; }
    QString cursorTheme() const { return m_cursorTheme; }
    int cursorSize() const { return m_cursorSize; }
    QStringList availableCursorThemes() const { return m_availableCursorThemes; }
    int currentLayoutIndex() const { return m_currentLayoutIndex; }
    QString currentLayoutCode() const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE void toggleLayout(const QString &code);
    Q_INVOKABLE void setLayouts(const QStringList &layouts);
    Q_INVOKABLE void setToggleShortcut(const QString &shortcutId);
    Q_INVOKABLE void setRepeatDelay(int ms);
    Q_INVOKABLE void setRepeatRate(int cps);
    Q_INVOKABLE void setPointerSpeed(double speed);
    Q_INVOKABLE void setNaturalScroll(bool on);
    Q_INVOKABLE void setTapToClick(bool on);
    Q_INVOKABLE void setWindowDecorations(bool on);
    Q_INVOKABLE void setCursorTheme(const QString &theme);
    Q_INVOKABLE void setCursorSize(int size);
    Q_INVOKABLE void nextLayout();

    // Чистые функции для модульных тестов
    static QString layoutShortLabel(const QString &code);
    static QString grpOptionForShortcut(const QString &shortcutId);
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

    static QString userConfigDir();
    static QString systemConfigDir();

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

    QStringList m_layouts{ QStringLiteral("us"), QStringLiteral("ru") };
    QString m_toggleShortcut = QStringLiteral("alt_shift");
    int m_repeatDelay = 400;
    int m_repeatRate = 25;
    double m_pointerSpeed = 0.0;
    bool m_naturalScroll = false;
    bool m_tapToClick = true;
    bool m_windowDecorations = true;
    QString m_cursorTheme;
    int m_cursorSize = 24;
    QStringList m_availableCursorThemes;
    int m_currentLayoutIndex = 0;

    QTimer m_saveTimer;
    bool m_reconfigureEnabled = true;

    wl_keyboard *m_wlKeyboard = nullptr;
    VirtualKeyboardManager *m_vkbManager = nullptr;
    VirtualKeyboardDevice *m_vkbDevice = nullptr;
    QByteArray m_keymapData;
    uint m_keymapFormat = 0;
    bool m_vkbKeymapSent = false;
};
