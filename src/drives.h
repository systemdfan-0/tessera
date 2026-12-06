#pragma once
#include <QDBusMessage>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include "singleton.h"

class QDBusServiceWatcher;

// Съёмные диски через UDisks2 (системная шина D-Bus). При появлении
// файловой системы на USB/съёмном диске показываем уведомление Tessera
// с действиями «Открыть» и «Игнорировать». Автомонтирования без клика нет.
class Drives : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)

public:
    TESSERA_SINGLETON(Drives)
    explicit Drives(QObject *parent = nullptr);
    ~Drives() override;

    bool available() const { return m_available; }
    QVariantList devices() const { return m_devices; }

    // Подписка на UDisks2 (вызывается из main.cpp в сеансе Tessera).
    bool start();

    Q_INVOKABLE void open(const QString &objectPath);
    Q_INVOKABLE void unmount(const QString &objectPath);
    Q_INVOKABLE void eject(const QString &objectPath);

    // Чистые функции, покрытые модульными тестами.
    static bool isRemovableDrive(const QVariantMap &driveProperties);
    static bool shouldOfferMount(const QVariantMap &driveProperties,
                                 const QVariantMap &blockProperties);
    static QString firstMountPoint(const QVariant &mountPoints);
    static QString driveLabel(const QVariantMap &blockProperties,
                              const QString &objectPath = QString());
    static QString notificationSummary(const QString &label);
    static QString deviceBaseName(const QVariant &device);
    // UDisks2.Error.AlreadyMounted / NotMounted: перед ошибкой стоит
    // перечитать MountPoints — диск мог смонтироваться/размонтироваться
    // параллельно (например, из другого приложения).
    static bool isMountRetryError(const QString &errorName);
    // Чистое обновление записи диска по PropertiesChanged для
    // org.freedesktop.UDisks2.Filesystem/Block.
    static QVariantMap applyPropertiesChange(const QVariantMap &entry,
                                             const QString &interfaceName,
                                             const QVariantMap &changedProperties);

signals:
    void changed();

private slots:
    void onInterfacesAdded(const QDBusMessage &message);
    void onInterfacesRemoved(const QDBusMessage &message);
    void onPropertiesChanged(const QDBusMessage &message);

private:
    void subscribe();
    void refresh();
    void subscribeProperties(const QString &objectPath);
    void unsubscribeProperties(const QString &objectPath);
    void clearPropertySubscriptions();
    void handleObject(const QString &objectPath, const QVariantMap &interfaces, bool notifyInsert);
    void queryDrive(const QString &objectPath,
                    const QVariantMap &blockProperties,
                    const QVariantMap &filesystemProperties,
                    const QString &drivePath,
                    bool notifyInsert);
    void addDevice(const QString &objectPath,
                   const QVariantMap &blockProperties,
                   const QVariantMap &filesystemProperties,
                   const QVariantMap &driveProperties,
                   bool notifyInsert);
    void notifyInserted(const QString &objectPath, const QString &label);
    void retryMountWithCurrentMountPoint(const QString &objectPath,
                                         const QString &originalError);
    void rebuildDevices();
    void showError(const QString &summary, const QString &body);

    bool m_started = false;
    bool m_subscribed = false;
    bool m_available = false;
    QDBusServiceWatcher *m_watcher = nullptr;

    QMap<QString, QVariantMap> m_entries; // object path -> данные диска
    QSet<QString> m_notified;
    QSet<QString> m_querying;
    QSet<QString> m_propertySubscriptions; // object path -> PropertiesChanged
    QMap<uint, QString> m_pendingActions; // id уведомления -> object path
    QVariantList m_devices;
};
