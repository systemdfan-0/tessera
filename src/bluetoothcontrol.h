#pragma once
#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include "singleton.h"

using BlueZInterfaceMap = QMap<QString, QVariantMap>;
using BlueZManagedObjects = QMap<QDBusObjectPath, BlueZInterfaceMap>;
#ifndef TESSERA_METATYPE_STR_VARMAP_DEFINED
#define TESSERA_METATYPE_STR_VARMAP_DEFINED
Q_DECLARE_METATYPE(BlueZInterfaceMap)
#endif
Q_DECLARE_METATYPE(BlueZManagedObjects)

class BlueZAgentAdaptor;
class QDBusServiceWatcher;

// Управление Bluetooth через D-Bus BlueZ (org.bluez):
// питание адаптера, поиск устройств, сопряжение (Agent1), подключение/отключение и удаление.
class BluetoothControl : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool powered READ powered NOTIFY changed)
    Q_PROPERTY(bool discovering READ discovering NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)
    Q_PROPERTY(QString confirmDeviceName READ confirmDeviceName NOTIFY changed)
    Q_PROPERTY(QString confirmPasskey READ confirmPasskey NOTIFY changed)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)

public:
    struct ParsedState {
        bool hasAdapter = false;
        QString adapterPath;
        bool powered = false;
        bool discovering = false;
        QVariantList devices;
    };

    TESSERA_SINGLETON(BluetoothControl)
    explicit BluetoothControl(QObject *parent = nullptr);
    ~BluetoothControl() override;

    bool available() const { return m_available; }
    bool powered() const { return m_powered; }
    bool discovering() const { return m_discovering; }
    QString lastError() const { return m_lastError; }
    QString confirmDeviceName() const { return m_confirmDeviceName; }
    QString confirmPasskey() const { return m_confirmPasskey; }
    QVariantList devices() const { return m_devices; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPowered(bool on);
    Q_INVOKABLE void setDiscovering(bool on);
    Q_INVOKABLE void connectDevice(const QString &path);
    Q_INVOKABLE void disconnectDevice(const QString &path);
    Q_INVOKABLE void removeDevice(const QString &path);
    Q_INVOKABLE void respondConfirmation(bool accept);

    // Чистые функции для модульных тестов
    static QString deviceDisplayName(const QString &alias, const QString &name, const QString &address);
    static QVariantList sortDevices(QVariantList list);
    static ParsedState parseManagedObjects(const BlueZManagedObjects &objects);

    // Обработка вызова BlueZ Agent1
    void handleRequestConfirmation(const QString &devicePath, uint passkey, const QDBusMessage &msg);
    void cancelConfirmation();

signals:
    void changed();

private slots:
    void onInterfacesChanged();
    void onPropertiesChanged(const QString &iface, const QVariantMap &changedProps, const QStringList &);

private:
    void ensureAgentAndSignals();
    void ensureServiceWatcher();
    void setTrustedAndConnect(const QString &path);
    friend class BlueZAgentAdaptor;
    // Запросы агента принимаем только для устройства, которое сопрягаем мы сами
    bool isOwnPairing(const QString &path) const { return m_pairingPaths.contains(path); }
    bool isPairedDevice(const QString &path) const;
    QSet<QString> m_pairingPaths;

    bool m_available = false;
    bool m_powered = false;
    bool m_discovering = false;
    bool m_refreshing = false;
    bool m_signalsSubscribed = false;
    bool m_agentRegistered = false;
    bool m_agentRegistrationPending = false;

    QString m_adapterPath;
    QString m_lastError;
    QString m_confirmDeviceName;
    QString m_confirmPasskey;
    QVariantList m_devices;

    QTimer m_discoveryTimer;
    BlueZAgentAdaptor *m_agentAdaptor = nullptr;
    QDBusServiceWatcher *m_serviceWatcher = nullptr;
    bool m_hasPendingConfirm = false;
    QDBusMessage m_pendingConfirmMsg;
};

class BlueZAgentAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit BlueZAgentAdaptor(BluetoothControl *owner);

public slots:
    void Release();
    QString RequestPinCode(const QDBusObjectPath &device, const QDBusMessage &message);
    uint RequestPasskey(const QDBusObjectPath &device, const QDBusMessage &message);
    void DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort entered);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &pincode);
    void RequestConfirmation(const QDBusObjectPath &device, uint passkey, const QDBusMessage &message);
    void RequestAuthorization(const QDBusObjectPath &device, const QDBusMessage &message);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid, const QDBusMessage &message);
    void Cancel();

private:
    BluetoothControl *m_owner;
};
