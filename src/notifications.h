#pragma once
#include <QDateTime>
#include <QDBusAbstractAdaptor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include "singleton.h"

class NotificationsAdaptor;

// Сервер org.freedesktop.Notifications на сессионной шине D-Bus и хранилище уведомлений Tessera.
// Захватывает имя только если оно свободно или активен сеанс Tessera (XDG_CURRENT_DESKTOP=Tessera).
class Notifications : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(int unreadCount READ unreadCount NOTIFY changed)
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(QVariantMap currentToast READ currentToast NOTIFY toastChanged)
    Q_PROPERTY(bool dnd READ dnd WRITE setDnd NOTIFY dndChanged)

public:
    static constexpr int MaxHistory = 50;
    static constexpr int DefaultToastMs = 6000;

    TESSERA_SINGLETON(Notifications)
    explicit Notifications(QObject *parent = nullptr);

    bool active() const { return m_active; }
    int unreadCount() const;
    QVariantList items() const;
    QVariantMap currentToast() const;
    bool dnd() const { return m_dnd; }
    void setDnd(bool on);

    // Регистрация в org.freedesktop.Notifications (безопасно для чужих DE)
    bool startService();

    // Прямой вызов для D-Bus-адаптера и модульных тестов
    uint receiveNotification(const QString &appName,
                             uint replacesId,
                             const QString &appIcon,
                             const QString &summary,
                             const QString &body,
                             const QStringList &actions,
                             const QVariantMap &hints,
                             int expireTimeout);
    void closeNotificationById(uint id, uint reason = 3);

    Q_INVOKABLE int unreadForApp(const QString &appId, const QString &appName = QString()) const;
    Q_INVOKABLE void markAllRead();
    Q_INVOKABLE void markAppRead(const QString &appId, const QString &appName = QString());
    Q_INVOKABLE void dismiss(uint id);
    Q_INVOKABLE void expireToast(uint id);
    Q_INVOKABLE void invokeAction(uint id, const QString &actionKey = QStringLiteral("default"));
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE void configureToastWindow(QObject *window);

    // Демонстрационные уведомления для снимков экрана (только --screenshot).
    void seedDemoNotifications();
    // Относительное время для центра уведомлений: «только что», «5 мин назад»,
    // «вчера, 14:20». nowMs = 0 означает текущий момент.
    Q_INVOKABLE QString relativeTime(qint64 timestampMs) const;

    // Чистые вспомогательные функции (покрыты ctest)
    static bool isTesseraSession(const QString &xdgCurrentDesktop);
    static QString normalizeDesktopEntry(const QString &raw);
    static QString resolveDesktopEntry(const QString &appName, const QVariantMap &hints);
    static QVariantList parseActions(const QStringList &actions);
    static QString stripMarkup(const QString &text);
    static int resolveTimeoutMs(int expireTimeout, int defaultMs = DefaultToastMs);
    static QString relativeTimeText(qint64 timestampMs, qint64 nowMs);

signals:
    void activeChanged();
    void changed();
    void toastChanged();
    void dndChanged();
    void notificationClosed(uint id, uint reason);
    void actionInvoked(uint id, const QString &actionKey);

private:
    struct Entry {
        uint id = 0;
        QString appName;
        QString desktopEntry;
        QString appIcon;
        QString summary;
        QString body;
        QVariantList actions;
        bool hasDefaultAction = false;
        int timeoutMs = DefaultToastMs;
        qint64 timestampMs = 0;
        bool read = false;
    };

    static QVariantMap toVariantMap(const Entry &e);
    static bool matchesApp(const Entry &e, const QString &normId, const QString &normName);
    int indexOfId(uint id) const;
    void showNextToast();

    QList<Entry> m_entries;
    uint m_nextId = 1;
    uint m_currentToastId = 0;
    bool m_active = false;
    bool m_dnd = false;
    NotificationsAdaptor *m_adaptor = nullptr;
};

// D-Bus интерфейс org.freedesktop.Notifications (Desktop Notifications Spec 1.2)
class NotificationsAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

public:
    explicit NotificationsAdaptor(Notifications *parent);

public slots:
    uint Notify(const QString &app_name,
                uint replaces_id,
                const QString &app_icon,
                const QString &summary,
                const QString &body,
                const QStringList &actions,
                const QVariantMap &hints,
                int expire_timeout);
    void CloseNotification(uint id);
    QStringList GetCapabilities();
    QString GetServerInformation(QString &vendor, QString &version, QString &spec_version);

signals:
    void NotificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &action_key);

private:
    Notifications *m_owner;
};
