#pragma once
#include <QDBusAbstractAdaptor>
#include <QMap>
#include <QObject>
#include "singleton.h"

class IdleInhibitManager;
class ScreenSaverAdaptor;

// Мост от D-Bus-интерфейса org.freedesktop.ScreenSaver к Wayland-протоколу
// zwp_idle_inhibit_manager_v1. Нужен для приложений (mpv, VLC, SDL и
// xdg-desktop-portal-gtk), которые просят «не гасить экран», но не умеют
// native idle-inhibit. Wayfire и labwc учитывают эти ингибиторы, а значит их
// видят и idle-плагин Wayfire, и swayidle через ext-idle-notify.
class ScreenSaver : public QObject
{
    Q_OBJECT
public:
    TESSERA_SINGLETON(ScreenSaver)
    explicit ScreenSaver(QObject *parent = nullptr);
    ~ScreenSaver() override;

    // Захватывает имя org.freedesktop.ScreenSaver, если оно свободно.
    bool startService();
    bool inhibited() const { return m_inhibited; }

    // Чистая проверка cookie для модульных тестов.
    static bool isValidCookie(uint cookie) { return cookie != 0; }

signals:
    void inhibitedChanged();

private:
    friend class ScreenSaverAdaptor;
    uint addInhibitor(const QString &applicationName, const QString &reason);
    void removeInhibitor(uint cookie);
    QObject *createInhibitor();
    void updateInhibited();

    ScreenSaverAdaptor *m_adaptor = nullptr;
    IdleInhibitManager *m_manager = nullptr;
    QMap<uint, QObject *> m_inhibitors;
    uint m_nextCookie = 1;
    bool m_started = false;
    bool m_inhibited = false;
};

// D-Bus интерфейс org.freedesktop.ScreenSaver (freedesktop.org ScreenSaver 2.4).
// Его же использует xdg-desktop-portal-gtk как fallback для Inhibit вне GNOME.
class ScreenSaverAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.ScreenSaver")

public:
    explicit ScreenSaverAdaptor(ScreenSaver *parent);

public slots:
    uint Inhibit(const QString &applicationName, const QString &reason);
    void UnInhibit(uint cookie);
    bool GetActive();
    void SimulateUserActivity();
    void LockScreen();

signals:
    void ActiveChanged(bool active);

private:
    ScreenSaver *m_owner;
};
