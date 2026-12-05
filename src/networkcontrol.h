#pragma once
#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include "singleton.h"

using NMSettingsMap = QMap<QString, QVariantMap>;
#ifndef TESSERA_METATYPE_STR_VARMAP_DEFINED
#define TESSERA_METATYPE_STR_VARMAP_DEFINED
Q_DECLARE_METATYPE(NMSettingsMap)
#endif

class NMSecretAgentAdaptor;
class QDBusServiceWatcher;

// Управление Wi-Fi через D-Bus NetworkManager:
// список сетей, статус Ethernet, подключение (с паролем или к сохранённой сети) и SecretAgent.
class NetworkControl : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY changed)
    Q_PROPERTY(bool ethernetConnected READ ethernetConnected NOTIFY changed)
    Q_PROPERTY(bool scanning READ scanning NOTIFY changed)
    Q_PROPERTY(bool connecting READ connecting NOTIFY changed)
    Q_PROPERTY(QString activeSsid READ activeSsid NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)
    Q_PROPERTY(QString pendingSecretSsid READ pendingSecretSsid NOTIFY changed)
    Q_PROPERTY(QVariantList accessPoints READ accessPoints NOTIFY changed)

public:
    TESSERA_SINGLETON(NetworkControl)
    explicit NetworkControl(QObject *parent = nullptr);
    ~NetworkControl() override;

    bool available() const { return m_available; }
    bool wifiEnabled() const { return m_wifiEnabled; }
    bool ethernetConnected() const { return m_ethernetConnected; }
    bool scanning() const { return m_scanning; }
    bool connecting() const { return m_connecting; }
    QString activeSsid() const { return m_activeSsid; }
    QString lastError() const { return m_lastError; }
    QString pendingSecretSsid() const { return m_pendingSecretSsid; }
    QVariantList accessPoints() const { return m_accessPoints; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setWifiEnabled(bool on);
    Q_INVOKABLE void scan();
    Q_INVOKABLE void connectToNetwork(const QString &ssid,
                                          const QString &apPath,
                                          const QString &password = QString(),
                                          bool secured = true);
    Q_INVOKABLE void disconnectWifi();
    Q_INVOKABLE void provideSecret(const QString &password);
    Q_INVOKABLE void cancelSecret();

    // Чистые вспомогательные функции для модульных тестов
    static QVariantList deduplicateAccessPoints(const QVariantList &raw);
    static NMSettingsMap buildWifiConnectionSettings(const QString &ssid,
                                                     const QString &password,
                                                     bool secured);

    // Обработка запроса SecretAgent
    void handleGetSecrets(const NMSettingsMap &connection,
                          const QString &settingName,
                          const QDBusMessage &msg);
    void handleCancelGetSecrets();

signals:
    void changed();

private:
    void ensureAgentRegistered();
    void ensureServiceWatcher();
    void fetchAccessPoints(const QString &devicePath,
                           const QMap<QString, QString> &savedBySsid);

    bool m_available = false;
    bool m_wifiEnabled = false;
    bool m_ethernetConnected = false;
    bool m_scanning = false;
    bool m_connecting = false;
    bool m_refreshing = false;
    bool m_agentRegistered = false;
    bool m_agentRegistrationPending = false;

    QString m_wifiDevicePath;
    QString m_activeSsid;
    QString m_lastError;
    QString m_pendingSecretSsid;
    QMap<QString, QString> m_savedConnections; // ssid -> connection object path
    QVariantList m_accessPoints;

    NMSecretAgentAdaptor *m_agentAdaptor = nullptr;
    QDBusServiceWatcher *m_serviceWatcher = nullptr;
    bool m_hasPendingSecretReply = false;
    QString m_pendingSecretSetting;
    QString m_pendingSecretKeyName;
    QDBusMessage m_pendingSecretReply;
};

class NMSecretAgentAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.NetworkManager.SecretAgent")

public:
    explicit NMSecretAgentAdaptor(NetworkControl *owner);

public slots:
    NMSettingsMap GetSecrets(const NMSettingsMap &connection,
                             const QDBusObjectPath &connection_path,
                             const QString &setting_name,
                             const QStringList &hints,
                             uint flags,
                             const QDBusMessage &message);
    void CancelGetSecrets(const QDBusObjectPath &connection_path, const QString &setting_name);
    void SaveSecrets(const NMSettingsMap &connection, const QDBusObjectPath &connection_path);
    void DeleteSecrets(const NMSettingsMap &connection, const QDBusObjectPath &connection_path);

private:
    NetworkControl *m_owner;
};
