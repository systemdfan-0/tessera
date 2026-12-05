#include "networkcontrol.h"

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QSet>
#include <QTimer>
#include <QUuid>
#include <algorithm>
#include <memory>

namespace {
// Сеанс Tessera: XDG_CURRENT_DESKTOP содержит «Tessera» (без зависимости от Toplevels, чтобы тесты линковались)
bool inTesseraSessionEnv()
{
    const QStringList parts = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':'), Qt::SkipEmptyParts);
    for (const QString &p : parts)
        if (p.trimmed().compare(QLatin1String("tessera"), Qt::CaseInsensitive) == 0) return true;
    return false;
}
} // namespace


namespace {

constexpr auto kNmService = "org.freedesktop.NetworkManager";
constexpr auto kNmPath = "/org/freedesktop/NetworkManager";
constexpr auto kNmIface = "org.freedesktop.NetworkManager";
constexpr auto kNmSettingsPath = "/org/freedesktop/NetworkManager/Settings";
constexpr auto kNmSettingsIface = "org.freedesktop.NetworkManager.Settings";
constexpr auto kNmConnIface = "org.freedesktop.NetworkManager.Settings.Connection";
constexpr auto kNmDeviceIface = "org.freedesktop.NetworkManager.Device";
constexpr auto kNmWifiIface = "org.freedesktop.NetworkManager.Device.Wireless";
constexpr auto kNmApIface = "org.freedesktop.NetworkManager.AccessPoint";
constexpr auto kNmAgentMgrPath = "/org/freedesktop/NetworkManager/AgentManager";
constexpr auto kNmAgentMgrIface = "org.freedesktop.NetworkManager.AgentManager";
constexpr auto kPropsIface = "org.freedesktop.DBus.Properties";
constexpr auto kTesseraAgentId = "io.github.systemdfan.Tessera";
constexpr auto kSecSetting = "802-11-wireless-security";

constexpr uint kDeviceEthernet = 1;
constexpr uint kDeviceWifi = 2;
constexpr uint kDeviceStateActivated = 100;

QDBusPendingCall asyncCall(const QString &path,
                           const QString &iface,
                           const QString &method,
                           const QVariantList &args = {})
{
    QDBusMessage msg = QDBusMessage::createMethodCall(QLatin1String(kNmService), path, iface, method);
    if (!args.isEmpty()) msg.setArguments(args);
    return QDBusConnection::systemBus().asyncCall(msg, 5000);
}

bool skipAgentsInEnvironment()
{
    if (qEnvironmentVariableIsSet("TESSERA_DISABLE_DBUS_AGENTS")) return true;
    return qGuiApp && QGuiApplication::platformName().compare(QLatin1String("offscreen"), Qt::CaseInsensitive) == 0;
}

} // namespace

NMSecretAgentAdaptor::NMSecretAgentAdaptor(NetworkControl *owner)
    : QDBusAbstractAdaptor(owner)
    , m_owner(owner)
{
}

NMSettingsMap NMSecretAgentAdaptor::GetSecrets(const NMSettingsMap &connection,
                                               const QDBusObjectPath &,
                                               const QString &setting_name,
                                               const QStringList &,
                                               uint,
                                               const QDBusMessage &message)
{
    if (m_owner)
        m_owner->handleGetSecrets(connection, setting_name, message);
    return {};
}

void NMSecretAgentAdaptor::CancelGetSecrets(const QDBusObjectPath &, const QString &)
{
    if (m_owner)
        m_owner->handleCancelGetSecrets();
}

// Мы не владеем секретами: NM хранит их как system-owned. Save/Delete обязаны
// завершаться успешно, иначе NM сочтёт агент сломанным и подключение не пройдёт.
void NMSecretAgentAdaptor::SaveSecrets(const NMSettingsMap &, const QDBusObjectPath &) {}
void NMSecretAgentAdaptor::DeleteSecrets(const NMSettingsMap &, const QDBusObjectPath &) {}

NetworkControl::NetworkControl(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<NMSettingsMap>();
    ensureServiceWatcher();
}

NetworkControl::~NetworkControl()
{
    cancelSecret();
}

QVariantList NetworkControl::deduplicateAccessPoints(const QVariantList &raw)
{
    QMap<QString, QVariantMap> bySsid;
    for (const QVariant &v : raw) {
        const QVariantMap ap = v.toMap();
        const QString ssid = ap.value(QStringLiteral("ssid")).toString().trimmed();
        if (ssid.isEmpty()) continue;

        const int strength = ap.value(QStringLiteral("strength")).toInt();
        const bool active = ap.value(QStringLiteral("active")).toBool();
        const bool secured = ap.value(QStringLiteral("secured")).toBool();
        const bool saved = ap.value(QStringLiteral("saved")).toBool();

        if (!bySsid.contains(ssid)) {
            QVariantMap entry = ap;
            entry.insert(QStringLiteral("ssid"), ssid);
            bySsid.insert(ssid, entry);
        } else {
            QVariantMap cur = bySsid.value(ssid);
            const bool curActive = cur.value(QStringLiteral("active")).toBool();
            const bool curSaved = cur.value(QStringLiteral("saved")).toBool();
            const bool curSecured = cur.value(QStringLiteral("secured")).toBool();
            const int curStrength = cur.value(QStringLiteral("strength")).toInt();
            // Активная точка доступа всегда важнее, иначе выбираем с наибольшим сигналом
            if ((active && !curActive) || (active == curActive && strength > curStrength)) {
                cur = ap;
                cur.insert(QStringLiteral("ssid"), ssid);
            }
            cur.insert(QStringLiteral("active"), curActive || active);
            cur.insert(QStringLiteral("saved"), curSaved || saved);
            cur.insert(QStringLiteral("secured"), curSecured || secured);
            bySsid.insert(ssid, cur);
        }
    }

    QVariantList out;
    out.reserve(bySsid.size());
    for (const QVariantMap &m : std::as_const(bySsid))
        out.append(m);

    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        const bool actA = ma.value(QStringLiteral("active")).toBool();
        const bool actB = mb.value(QStringLiteral("active")).toBool();
        if (actA != actB) return actA;
        const int strA = ma.value(QStringLiteral("strength")).toInt();
        const int strB = mb.value(QStringLiteral("strength")).toInt();
        if (strA != strB) return strA > strB;
        return QString::localeAwareCompare(ma.value(QStringLiteral("ssid")).toString(),
                                           mb.value(QStringLiteral("ssid")).toString()) < 0;
    });
    return out;
}

NMSettingsMap NetworkControl::buildWifiConnectionSettings(const QString &ssid,
                                                          const QString &password,
                                                          bool secured)
{
    NMSettingsMap map;
    QVariantMap conn;
    conn.insert(QStringLiteral("id"), ssid);
    conn.insert(QStringLiteral("type"), QStringLiteral("802-11-wireless"));
    conn.insert(QStringLiteral("uuid"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    map.insert(QStringLiteral("connection"), conn);

    QVariantMap wifi;
    wifi.insert(QStringLiteral("ssid"), ssid.toUtf8());
    wifi.insert(QStringLiteral("mode"), QStringLiteral("infrastructure"));
    map.insert(QStringLiteral("802-11-wireless"), wifi);

    if (secured) {
        QVariantMap sec;
        sec.insert(QStringLiteral("key-mgmt"), QStringLiteral("wpa-psk"));
        if (!password.isEmpty())
            sec.insert(QStringLiteral("psk"), password);
        map.insert(QStringLiteral("802-11-wireless-security"), sec);
    }
    return map;
}

void NetworkControl::ensureServiceWatcher()
{
    if (m_serviceWatcher) return;
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return;

    // Следим за появлением/исчезновением NM: после рестарта демона агент нужно регистрировать заново
    m_serviceWatcher = new QDBusServiceWatcher(QString::fromLatin1(kNmService), bus,
                                               QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(m_serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) {
                m_agentRegistered = false;
                m_agentRegistrationPending = false;
                if (newOwner.isEmpty()) {
                    // NM ушёл — отменяем висящий запрос пароля, иначе он никогда не завершится
                    cancelSecret();
                    return;
                }
                ensureAgentRegistered();
            });
}

void NetworkControl::ensureAgentRegistered()
{
    ensureServiceWatcher();
    if (m_agentRegistered || m_agentRegistrationPending) return;
    if (skipAgentsInEnvironment()) return;
    // Агент паролей — только в сеансе Tessera: в GNOME/KDE свой, его не подменяем
    if (!inTesseraSessionEnv()) return;
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return;

    if (!m_agentAdaptor)
        m_agentAdaptor = new NMSecretAgentAdaptor(this);
    bus.registerObject(QStringLiteral("/org/freedesktop/NetworkManager/SecretAgent"), this);

    m_agentRegistrationPending = true;
    auto *watcher = new QDBusPendingCallWatcher(
        asyncCall(QLatin1String(kNmAgentMgrPath), QLatin1String(kNmAgentMgrIface),
                  QStringLiteral("Register"), { QString::fromLatin1(kTesseraAgentId) }), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]() {
        QDBusPendingReply<> reply = *watcher;
        watcher->deleteLater();
        m_agentRegistrationPending = false;
        // Флаг выставляем только после подтверждения от NM
        m_agentRegistered = !reply.isError();
    });
}

void NetworkControl::refresh()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        if (m_available) { m_available = false; emit changed(); }
        return;
    }
    if (m_refreshing) return;
    m_refreshing = true;

    struct State {
        bool wirelessEnabled = false;
        bool ethernetConnected = false;
        QString wifiDevice;
        QMap<QString, QString> savedBySsid;
        int pendingSteps = 3; // GetAll(NM) + GetDevices + ListConnections
    };
    auto st = std::make_shared<State>();

    auto maybeDone = [this, st]() {
        if (--st->pendingSteps > 0) return;
        m_wifiEnabled = st->wirelessEnabled;
        m_ethernetConnected = st->ethernetConnected;
        m_wifiDevicePath = st->wifiDevice;
        m_savedConnections = st->savedBySsid;

        if (!m_wifiDevicePath.isEmpty()) {
            fetchAccessPoints(m_wifiDevicePath, st->savedBySsid);
        } else {
            m_refreshing = false;
            m_activeSsid.clear();
            m_accessPoints.clear();
            emit changed();
        }
    };

    // 1. WirelessEnabled
    auto *nmPropsWatcher = new QDBusPendingCallWatcher(
        asyncCall(QLatin1String(kNmPath), QLatin1String(kPropsIface), QStringLiteral("GetAll"),
                  { QString::fromLatin1(kNmIface) }), this);
    connect(nmPropsWatcher, &QDBusPendingCallWatcher::finished, this, [this, st, nmPropsWatcher, maybeDone]() {
        QDBusPendingReply<QVariantMap> reply = *nmPropsWatcher;
        nmPropsWatcher->deleteLater();
        if (!reply.isError()) {
            m_available = true;
            st->wirelessEnabled = reply.value().value(QStringLiteral("WirelessEnabled")).toBool();
            ensureAgentRegistered();
        } else {
            m_available = false;
        }
        maybeDone();
    });

    // 2. GetDevices -> Wi-Fi / Ethernet
    auto *devWatcher = new QDBusPendingCallWatcher(
        asyncCall(QLatin1String(kNmPath), QLatin1String(kNmIface), QStringLiteral("GetDevices")), this);
    connect(devWatcher, &QDBusPendingCallWatcher::finished, this, [this, st, devWatcher, maybeDone]() {
        QDBusPendingReply<QList<QDBusObjectPath>> reply = *devWatcher;
        devWatcher->deleteLater();
        if (reply.isError() || reply.value().isEmpty()) {
            maybeDone();
            return;
        }
        const QList<QDBusObjectPath> paths = reply.value();
        auto left = std::make_shared<int>(paths.size());
        for (const QDBusObjectPath &p : paths) {
            auto *dw = new QDBusPendingCallWatcher(
                asyncCall(p.path(), QLatin1String(kPropsIface), QStringLiteral("GetAll"),
                          { QString::fromLatin1(kNmDeviceIface) }), this);
            connect(dw, &QDBusPendingCallWatcher::finished, this, [p, st, dw, left, maybeDone]() {
                QDBusPendingReply<QVariantMap> pr = *dw;
                dw->deleteLater();
                if (!pr.isError()) {
                    const uint type = pr.value().value(QStringLiteral("DeviceType")).toUInt();
                    const uint state = pr.value().value(QStringLiteral("State")).toUInt();
                    if (type == kDeviceWifi && st->wifiDevice.isEmpty())
                        st->wifiDevice = p.path();
                    else if (type == kDeviceEthernet && state == kDeviceStateActivated)
                        st->ethernetConnected = true;
                }
                if (--(*left) == 0) maybeDone();
            });
        }
    });

    // 3. ListConnections -> сохранённые SSID
    auto *connWatcher = new QDBusPendingCallWatcher(
        asyncCall(QLatin1String(kNmSettingsPath), QLatin1String(kNmSettingsIface),
                  QStringLiteral("ListConnections")), this);
    connect(connWatcher, &QDBusPendingCallWatcher::finished, this, [this, st, connWatcher, maybeDone]() {
        QDBusPendingReply<QList<QDBusObjectPath>> reply = *connWatcher;
        connWatcher->deleteLater();
        if (reply.isError() || reply.value().isEmpty()) {
            maybeDone();
            return;
        }
        const QList<QDBusObjectPath> paths = reply.value();
        auto left = std::make_shared<int>(paths.size());
        for (const QDBusObjectPath &cp : paths) {
            auto *cw = new QDBusPendingCallWatcher(
                asyncCall(cp.path(), QLatin1String(kNmConnIface), QStringLiteral("GetSettings")), this);
            connect(cw, &QDBusPendingCallWatcher::finished, this, [cp, st, cw, left, maybeDone]() {
                QDBusPendingReply<NMSettingsMap> sr = *cw;
                cw->deleteLater();
                if (!sr.isError()) {
                    const NMSettingsMap cfg = sr.value();
                    const QString type = cfg.value(QStringLiteral("connection")).value(QStringLiteral("type")).toString();
                    if (type == QLatin1String("802-11-wireless")) {
                        const QByteArray rawSsid = cfg.value(QStringLiteral("802-11-wireless")).value(QStringLiteral("ssid")).toByteArray();
                        const QString ssid = QString::fromUtf8(rawSsid).trimmed();
                        if (!ssid.isEmpty())
                            st->savedBySsid.insert(ssid, cp.path());
                    }
                }
                if (--(*left) == 0) maybeDone();
            });
        }
    });
}

void NetworkControl::fetchAccessPoints(const QString &devicePath,
                                       const QMap<QString, QString> &savedBySsid)
{
    struct ApBatch {
        QString activeApPath;
        QList<QDBusObjectPath> apPaths;
        int steps = 2;
    };
    auto batch = std::make_shared<ApBatch>();

    auto readAllAps = [this, batch, savedBySsid]() {
        if (--batch->steps > 0) return;
        if (batch->apPaths.isEmpty()) {
            m_refreshing = false;
            m_activeSsid.clear();
            m_accessPoints.clear();
            emit changed();
            return;
        }
        struct Collect {
            QVariantList raw;
            QString activeSsid;
            int left = 0;
        };
        auto col = std::make_shared<Collect>();
        col->left = batch->apPaths.size();

        for (const QDBusObjectPath &apObj : std::as_const(batch->apPaths)) {
            const QString apPath = apObj.path();
            auto *aw = new QDBusPendingCallWatcher(
                asyncCall(apPath, QLatin1String(kPropsIface), QStringLiteral("GetAll"),
                          { QString::fromLatin1(kNmApIface) }), this);
            connect(aw, &QDBusPendingCallWatcher::finished, this, [this, apPath, batch, savedBySsid, col, aw]() {
                QDBusPendingReply<QVariantMap> r = *aw;
                aw->deleteLater();
                if (!r.isError()) {
                    const QVariantMap props = r.value();
                    const QString ssid = QString::fromUtf8(props.value(QStringLiteral("Ssid")).toByteArray()).trimmed();
                    if (!ssid.isEmpty()) {
                        const int strength = props.value(QStringLiteral("Strength")).toInt();
                        const uint flags = props.value(QStringLiteral("Flags")).toUInt();
                        const uint wpa = props.value(QStringLiteral("WpaFlags")).toUInt();
                        const uint rsn = props.value(QStringLiteral("RsnFlags")).toUInt();
                        const bool secured = (flags & 1u) != 0 || wpa != 0 || rsn != 0;
                        const bool active = !batch->activeApPath.isEmpty() && apPath == batch->activeApPath;
                        if (active) col->activeSsid = ssid;

                        QVariantMap m;
                        m.insert(QStringLiteral("ssid"), ssid);
                        m.insert(QStringLiteral("apPath"), apPath);
                        m.insert(QStringLiteral("strength"), strength);
                        m.insert(QStringLiteral("secured"), secured);
                        m.insert(QStringLiteral("active"), active);
                        m.insert(QStringLiteral("saved"), savedBySsid.contains(ssid));
                        col->raw.append(m);
                    }
                }
                if (--col->left == 0) {
                    m_refreshing = false;
                    m_activeSsid = col->activeSsid;
                    m_accessPoints = deduplicateAccessPoints(col->raw);
                    emit changed();
                }
            });
        }
    };

    auto *activeWatcher = new QDBusPendingCallWatcher(
        asyncCall(devicePath, QLatin1String(kPropsIface), QStringLiteral("Get"),
                  { QString::fromLatin1(kNmWifiIface), QStringLiteral("ActiveAccessPoint") }), this);
    connect(activeWatcher, &QDBusPendingCallWatcher::finished, this, [batch, activeWatcher, readAllAps]() {
        QDBusPendingReply<QVariant> r = *activeWatcher;
        activeWatcher->deleteLater();
        if (!r.isError()) {
            const QDBusObjectPath p = qvariant_cast<QDBusObjectPath>(r.value());
            if (p.path() != QLatin1String("/"))
                batch->activeApPath = p.path();
        }
        readAllAps();
    });

    auto *apsWatcher = new QDBusPendingCallWatcher(
        asyncCall(devicePath, QLatin1String(kNmWifiIface), QStringLiteral("GetAllAccessPoints")), this);
    connect(apsWatcher, &QDBusPendingCallWatcher::finished, this, [batch, apsWatcher, readAllAps]() {
        QDBusPendingReply<QList<QDBusObjectPath>> r = *apsWatcher;
        apsWatcher->deleteLater();
        if (!r.isError())
            batch->apPaths = r.value();
        readAllAps();
    });
}

void NetworkControl::setWifiEnabled(bool on)
{
    if (!m_available) return;
    m_wifiEnabled = on;
    emit changed();
    auto *w = new QDBusPendingCallWatcher(
        asyncCall(QLatin1String(kNmPath), QLatin1String(kPropsIface), QStringLiteral("Set"),
                  { QString::fromLatin1(kNmIface), QStringLiteral("WirelessEnabled"),
                    QVariant::fromValue(QDBusVariant(on)) }), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        w->deleteLater();
        QTimer::singleShot(500, this, &NetworkControl::refresh);
    });
}

void NetworkControl::scan()
{
    if (!m_available || m_wifiDevicePath.isEmpty()) return;
    m_scanning = true;
    emit changed();
    auto *w = new QDBusPendingCallWatcher(
        asyncCall(m_wifiDevicePath, QLatin1String(kNmWifiIface), QStringLiteral("RequestScan"),
                  { QVariant::fromValue(QVariantMap{}) }), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        w->deleteLater();
        QTimer::singleShot(2500, this, [this]() {
            m_scanning = false;
            refresh();
        });
    });
}

void NetworkControl::connectToNetwork(const QString &ssid,
                                      const QString &apPath,
                                      const QString &password,
                                      bool secured)
{
    if (!m_available || m_wifiDevicePath.isEmpty() || ssid.trimmed().isEmpty())
        return;

    m_lastError.clear();
    m_connecting = true;
    emit changed();

    QDBusPendingCall call = [this, &ssid, &apPath, &password, secured]() {
        const QString savedPath = m_savedConnections.value(ssid);
        if (password.isEmpty() && !savedPath.isEmpty()) {
            return asyncCall(QLatin1String(kNmPath), QLatin1String(kNmIface), QStringLiteral("ActivateConnection"),
                             { QVariant::fromValue(QDBusObjectPath(savedPath)),
                               QVariant::fromValue(QDBusObjectPath(m_wifiDevicePath)),
                               QVariant::fromValue(QDBusObjectPath(apPath.isEmpty() ? QStringLiteral("/") : apPath)) });
        }
        const NMSettingsMap settings = buildWifiConnectionSettings(ssid, password, secured);
        return asyncCall(QLatin1String(kNmPath), QLatin1String(kNmIface), QStringLiteral("AddAndActivateConnection"),
                         { QVariant::fromValue(settings),
                           QVariant::fromValue(QDBusObjectPath(m_wifiDevicePath)),
                           QVariant::fromValue(QDBusObjectPath(apPath.isEmpty() ? QStringLiteral("/") : apPath)) });
    }();

    auto *w = new QDBusPendingCallWatcher(call, this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        m_connecting = false;
        if (w->isError())
            m_lastError = w->error().message();
        w->deleteLater();
        emit changed();
        QTimer::singleShot(1200, this, &NetworkControl::refresh);
    });
}

void NetworkControl::disconnectWifi()
{
    if (!m_available || m_wifiDevicePath.isEmpty()) return;
    auto *w = new QDBusPendingCallWatcher(
        asyncCall(m_wifiDevicePath, QLatin1String(kNmDeviceIface), QStringLiteral("Disconnect")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        w->deleteLater();
        QTimer::singleShot(500, this, &NetworkControl::refresh);
    });
}

void NetworkControl::handleGetSecrets(const NMSettingsMap &connection,
                                      const QString &settingName,
                                      const QDBusMessage &msg)
{
    auto replyNoSecrets = [&msg](const QString &reason) {
        msg.setDelayedReply(true);
        QDBusConnection::systemBus().send(msg.createErrorReply(
            QStringLiteral("org.freedesktop.NetworkManager.SecretAgent.NoSecrets"), reason));
    };

    // Спрашиваем только пароль Wi-Fi (PSK/WEP); VPN, 802.1X и прочее — не наше дело
    if (settingName != QLatin1String(kSecSetting)) {
        replyNoSecrets(QStringLiteral("Tessera handles only Wi-Fi passwords"));
        return;
    }

    const QVariantMap sec = connection.value(settingName);
    const QString keyMgmt = sec.value(QStringLiteral("key-mgmt")).toString().trimmed().toLower();
    QString keyName;
    if (keyMgmt == QLatin1String("wpa-psk") || keyMgmt == QLatin1String("sae")) {
        keyName = QStringLiteral("psk");
    } else if (keyMgmt == QLatin1String("none") || keyMgmt == QLatin1String("wep")) {
        // WEP-ключи в NM живут в том же setting-е как wep-key0
        keyName = QStringLiteral("wep-key0");
    } else {
        replyNoSecrets(QStringLiteral("Unsupported Wi-Fi security type"));
        return;
    }

    // Новый запрос приходит, пока старый висит: сначала закрываем старый UserCanceled
    if (m_hasPendingSecretReply)
        cancelSecret();

    msg.setDelayedReply(true);
    m_hasPendingSecretReply = true;
    m_pendingSecretReply = msg;
    m_pendingSecretSetting = settingName;
    m_pendingSecretKeyName = keyName;

    QString ssid = connection.value(QStringLiteral("connection")).value(QStringLiteral("id")).toString();
    if (ssid.isEmpty()) {
        const QByteArray raw = connection.value(QStringLiteral("802-11-wireless")).value(QStringLiteral("ssid")).toByteArray();
        ssid = QString::fromUtf8(raw);
    }
    m_pendingSecretSsid = ssid;
    emit changed();
}

void NetworkControl::handleCancelGetSecrets()
{
    // NM попросил отменить выдачу секрета: освобождаем состояние и отвечаем UserCanceled
    cancelSecret();
}

void NetworkControl::provideSecret(const QString &password)
{
    if (!m_hasPendingSecretReply) return;
    NMSettingsMap out;
    QVariantMap sec;
    sec.insert(m_pendingSecretKeyName.isEmpty() ? QStringLiteral("psk") : m_pendingSecretKeyName, password);
    out.insert(m_pendingSecretSetting.isEmpty() ? QString::fromLatin1(kSecSetting) : m_pendingSecretSetting, sec);

    QDBusConnection::systemBus().send(m_pendingSecretReply.createReply(QVariant::fromValue(out)));
    m_hasPendingSecretReply = false;
    m_pendingSecretSsid.clear();
    m_pendingSecretSetting.clear();
    m_pendingSecretKeyName.clear();
    emit changed();
}

void NetworkControl::cancelSecret()
{
    if (!m_hasPendingSecretReply) {
        // Даже если ответа нет, не оставляем «залипший» SSID в UI
        if (!m_pendingSecretSsid.isEmpty()) {
            m_pendingSecretSsid.clear();
            emit changed();
        }
        return;
    }
    QDBusConnection::systemBus().send(m_pendingSecretReply.createErrorReply(
        QStringLiteral("org.freedesktop.NetworkManager.SecretAgent.UserCanceled"),
        QStringLiteral("User canceled password input")));
    m_hasPendingSecretReply = false;
    m_pendingSecretSsid.clear();
    m_pendingSecretSetting.clear();
    m_pendingSecretKeyName.clear();
    emit changed();
}
