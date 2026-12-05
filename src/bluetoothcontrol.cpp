#include "bluetoothcontrol.h"

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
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

constexpr auto kBluezService = "org.bluez";
constexpr auto kBluezObjMgrIface = "org.freedesktop.DBus.ObjectManager";
constexpr auto kBluezAdapterIface = "org.bluez.Adapter1";
constexpr auto kBluezDeviceIface = "org.bluez.Device1";
constexpr auto kBluezAgentMgrIface = "org.bluez.AgentManager1";
constexpr auto kBluezAgentPath = "/io/github/systemdfan/Tessera/BtAgent";
constexpr auto kPropsIface = "org.freedesktop.DBus.Properties";

QDBusPendingCall bluezCall(const QString &path,
                           const QString &iface,
                           const QString &method,
                           const QVariantList &args = {})
{
    QDBusMessage msg = QDBusMessage::createMethodCall(QLatin1String(kBluezService), path, iface, method);
    if (!args.isEmpty()) msg.setArguments(args);
    return QDBusConnection::systemBus().asyncCall(msg, 8000);
}

bool skipAgentInEnvironment()
{
    if (qEnvironmentVariableIsSet("TESSERA_DISABLE_DBUS_AGENTS")) return true;
    return qGuiApp && QGuiApplication::platformName().compare(QLatin1String("offscreen"), Qt::CaseInsensitive) == 0;
}

} // namespace

BlueZAgentAdaptor::BlueZAgentAdaptor(BluetoothControl *owner)
    : QDBusAbstractAdaptor(owner)
    , m_owner(owner)
{
}

void BlueZAgentAdaptor::Release()
{
    // BlueZ отключил наш агент: регистрация больше недействительна
    if (m_owner) {
        m_owner->m_agentRegistered = false;
        m_owner->m_agentRegistrationPending = false;
        m_owner->cancelConfirmation();
    }
}
namespace {
void rejectAgentRequest(const QDBusMessage &message)
{
    message.setDelayedReply(true);
    QDBusConnection::systemBus().send(message.createErrorReply(
        QStringLiteral("org.bluez.Error.Rejected"), QStringLiteral("Rejected by Tessera")));
}
} // namespace

// Старые устройства без экрана (гарнитуры) просят PIN «0000» — отвечаем только при сопряжении, начатом нами
QString BlueZAgentAdaptor::RequestPinCode(const QDBusObjectPath &device, const QDBusMessage &message)
{
    if (m_owner && m_owner->isOwnPairing(device.path())) return QStringLiteral("0000");
    rejectAgentRequest(message);
    return {};
}
uint BlueZAgentAdaptor::RequestPasskey(const QDBusObjectPath &, const QDBusMessage &message)
{
    // TODO: добавить UI ввода passkey; пока отклоняем, чтобы BlueZ не сопрягал молча
    rejectAgentRequest(message);
    return 0;
}
void BlueZAgentAdaptor::DisplayPasskey(const QDBusObjectPath &, uint, ushort) {}
void BlueZAgentAdaptor::DisplayPinCode(const QDBusObjectPath &, const QString &) {}

void BlueZAgentAdaptor::RequestConfirmation(const QDBusObjectPath &device, uint passkey, const QDBusMessage &message)
{
    if (m_owner)
        m_owner->handleRequestConfirmation(device.path(), passkey, message);
}

// Входящее сопряжение без подтверждения — отклоняем: иначе любое устройство рядом сопрягается молча
void BlueZAgentAdaptor::RequestAuthorization(const QDBusObjectPath &device, const QDBusMessage &message)
{
    if (m_owner && m_owner->isOwnPairing(device.path())) return;
    rejectAgentRequest(message);
}
// Подключение к службе разрешаем только уже сопряжённым устройствам
void BlueZAgentAdaptor::AuthorizeService(const QDBusObjectPath &device, const QString &, const QDBusMessage &message)
{
    if (m_owner && (m_owner->isPairedDevice(device.path()) || m_owner->isOwnPairing(device.path()))) return;
    rejectAgentRequest(message);
}

bool BluetoothControl::isPairedDevice(const QString &path) const
{
    for (const QVariant &v : m_devices) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("path")).toString() == path)
            return m.value(QStringLiteral("paired")).toBool();
    }
    return false;
}
void BlueZAgentAdaptor::Cancel()
{
    if (m_owner) m_owner->cancelConfirmation();
}

BluetoothControl::BluetoothControl(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<BlueZInterfaceMap>();
    qDBusRegisterMetaType<BlueZManagedObjects>();

    m_discoveryTimer.setSingleShot(true);
    m_discoveryTimer.setInterval(20000);
    connect(&m_discoveryTimer, &QTimer::timeout, this, [this]() {
        if (m_discovering) setDiscovering(false);
    });
    ensureServiceWatcher();
}

BluetoothControl::~BluetoothControl()
{
    cancelConfirmation();
}

QString BluetoothControl::deviceDisplayName(const QString &alias, const QString &name, const QString &address)
{
    if (!alias.trimmed().isEmpty()) return alias.trimmed();
    if (!name.trimmed().isEmpty()) return name.trimmed();
    if (!address.trimmed().isEmpty()) return address.trimmed();
    return QStringLiteral("Bluetooth");
}

QVariantList BluetoothControl::sortDevices(QVariantList list)
{
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        const bool connA = ma.value(QStringLiteral("connected")).toBool();
        const bool connB = mb.value(QStringLiteral("connected")).toBool();
        if (connA != connB) return connA;
        const bool pairA = ma.value(QStringLiteral("paired")).toBool();
        const bool pairB = mb.value(QStringLiteral("paired")).toBool();
        if (pairA != pairB) return pairA;
        const int rssiA = ma.value(QStringLiteral("rssi"), -999).toInt();
        const int rssiB = mb.value(QStringLiteral("rssi"), -999).toInt();
        if (!pairA && rssiA != rssiB) return rssiA > rssiB;
        return QString::localeAwareCompare(ma.value(QStringLiteral("name")).toString(),
                                           mb.value(QStringLiteral("name")).toString()) < 0;
    });
    return list;
}

BluetoothControl::ParsedState BluetoothControl::parseManagedObjects(const BlueZManagedObjects &objects)
{
    ParsedState st;
    for (auto it = objects.constBegin(); it != objects.constEnd(); ++it) {
        const QString path = it.key().path();
        const BlueZInterfaceMap &ifaces = it.value();

        if (!st.hasAdapter && ifaces.contains(QLatin1String(kBluezAdapterIface))) {
            const QVariantMap ad = ifaces.value(QLatin1String(kBluezAdapterIface));
            st.hasAdapter = true;
            st.adapterPath = path;
            st.powered = ad.value(QStringLiteral("Powered")).toBool();
            st.discovering = ad.value(QStringLiteral("Discovering")).toBool();
        }

        if (ifaces.contains(QLatin1String(kBluezDeviceIface))) {
            const QVariantMap dev = ifaces.value(QLatin1String(kBluezDeviceIface));
            const QString addr = dev.value(QStringLiteral("Address")).toString();
            const QString alias = dev.value(QStringLiteral("Alias")).toString();
            const QString name = dev.value(QStringLiteral("Name")).toString();
            const bool paired = dev.value(QStringLiteral("Paired")).toBool();
            const bool connected = dev.value(QStringLiteral("Connected")).toBool();
            // Не засоряем список безымянными BLE-маяками, если они не спарены и не подключены
            if (name.trimmed().isEmpty() && alias.trimmed().isEmpty() && !paired && !connected)
                continue;

            QVariantMap m;
            m.insert(QStringLiteral("path"), path);
            m.insert(QStringLiteral("address"), addr);
            m.insert(QStringLiteral("name"), deviceDisplayName(alias, name, addr));
            m.insert(QStringLiteral("icon"), dev.value(QStringLiteral("Icon"), QStringLiteral("bluetooth")).toString());
            m.insert(QStringLiteral("paired"), paired);
            m.insert(QStringLiteral("trusted"), dev.value(QStringLiteral("Trusted")).toBool());
            m.insert(QStringLiteral("connected"), connected);
            m.insert(QStringLiteral("rssi"), dev.contains(QStringLiteral("RSSI")) ? dev.value(QStringLiteral("RSSI")).toInt() : -999);
            st.devices.append(m);
        }
    }
    st.devices = sortDevices(st.devices);
    return st;
}

void BluetoothControl::ensureServiceWatcher()
{
    if (m_serviceWatcher) return;
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return;

    // BlueZ мог перезапуститься: сбрасываем флаг и при возврате регистрируем агент заново
    m_serviceWatcher = new QDBusServiceWatcher(QString::fromLatin1(kBluezService), bus,
                                               QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(m_serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) {
                m_agentRegistered = false;
                m_agentRegistrationPending = false;
                if (newOwner.isEmpty()) {
                    // Устройство больше не может прислать подтверждение — закрываем висящий запрос
                    cancelConfirmation();
                    return;
                }
                ensureAgentAndSignals();
            });
}

void BluetoothControl::ensureAgentAndSignals()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return;
    ensureServiceWatcher();

    if (!m_signalsSubscribed) {
        m_signalsSubscribed = true;
        bus.connect(QLatin1String(kBluezService), QStringLiteral("/"), QLatin1String(kBluezObjMgrIface),
                    QStringLiteral("InterfacesAdded"), this, SLOT(onInterfacesChanged()));
        bus.connect(QLatin1String(kBluezService), QStringLiteral("/"), QLatin1String(kBluezObjMgrIface),
                    QStringLiteral("InterfacesRemoved"), this, SLOT(onInterfacesChanged()));
        bus.connect(QLatin1String(kBluezService), QString(), QLatin1String(kPropsIface),
                    QStringLiteral("PropertiesChanged"), this,
                    SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    }

    if (m_agentRegistered || m_agentRegistrationPending) return;
    // Агент сопряжения — только в сеансе Tessera: в GNOME/KDE свой агент, его не подменяем
    if (skipAgentInEnvironment() || !inTesseraSessionEnv()) return;

    if (!m_agentAdaptor)
        m_agentAdaptor = new BlueZAgentAdaptor(this);
    bus.registerObject(QLatin1String(kBluezAgentPath), this);

    m_agentRegistrationPending = true;
    struct Registration {
        int pending = 2;
        bool ok = true;
    };
    auto result = std::make_shared<Registration>();
    auto finish = [this, result]() {
        if (--result->pending > 0) return;
        m_agentRegistrationPending = false;
        m_agentRegistered = result->ok;
    };

    auto *regWatcher = new QDBusPendingCallWatcher(
        bluezCall(QStringLiteral("/org/bluez"), QLatin1String(kBluezAgentMgrIface),
                  QStringLiteral("RegisterAgent"),
                  { QVariant::fromValue(QDBusObjectPath(QLatin1String(kBluezAgentPath))),
                    QStringLiteral("KeyboardDisplay") }), this);
    connect(regWatcher, &QDBusPendingCallWatcher::finished, this, [regWatcher, result, finish]() {
        if (regWatcher->isError()) result->ok = false;
        regWatcher->deleteLater();
        finish();
    });

    auto *defWatcher = new QDBusPendingCallWatcher(
        bluezCall(QStringLiteral("/org/bluez"), QLatin1String(kBluezAgentMgrIface),
                  QStringLiteral("RequestDefaultAgent"),
                  { QVariant::fromValue(QDBusObjectPath(QLatin1String(kBluezAgentPath))) }), this);
    connect(defWatcher, &QDBusPendingCallWatcher::finished, this, [defWatcher, result, finish]() {
        if (defWatcher->isError()) result->ok = false;
        defWatcher->deleteLater();
        finish();
    });
}

void BluetoothControl::onInterfacesChanged()
{
    refresh();
}

void BluetoothControl::onPropertiesChanged(const QString &iface, const QVariantMap &, const QStringList &)
{
    if (iface == QLatin1String(kBluezAdapterIface) || iface == QLatin1String(kBluezDeviceIface))
        refresh();
}

void BluetoothControl::refresh()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        if (m_available) { m_available = false; emit changed(); }
        return;
    }
    if (m_refreshing) return;
    m_refreshing = true;

    auto *w = new QDBusPendingCallWatcher(
        bluezCall(QStringLiteral("/"), QLatin1String(kBluezObjMgrIface), QStringLiteral("GetManagedObjects")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        m_refreshing = false;
        QDBusPendingReply<BlueZManagedObjects> reply = *w;
        w->deleteLater();
        if (reply.isError()) {
            if (m_available) { m_available = false; emit changed(); }
            return;
        }
        const ParsedState st = parseManagedObjects(reply.value());
        m_available = st.hasAdapter;
        m_adapterPath = st.adapterPath;
        m_powered = st.powered;
        m_discovering = st.discovering;
        m_devices = st.devices;
        if (m_available) ensureAgentAndSignals();
        emit changed();
    });
}

void BluetoothControl::setPowered(bool on)
{
    if (!m_available || m_adapterPath.isEmpty()) return;
    m_powered = on;
    emit changed();
    auto *w = new QDBusPendingCallWatcher(
        bluezCall(m_adapterPath, QLatin1String(kPropsIface), QStringLiteral("Set"),
                  { QString::fromLatin1(kBluezAdapterIface), QStringLiteral("Powered"),
                    QVariant::fromValue(QDBusVariant(on)) }), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        if (w->isError()) m_lastError = w->error().message();
        w->deleteLater();
        QTimer::singleShot(300, this, &BluetoothControl::refresh);
    });
}

void BluetoothControl::setDiscovering(bool on)
{
    if (!m_available || m_adapterPath.isEmpty()) return;
    m_lastError.clear();
    m_discovering = on;
    emit changed();
    if (on) m_discoveryTimer.start();
    else m_discoveryTimer.stop();

    auto *w = new QDBusPendingCallWatcher(
        bluezCall(m_adapterPath, QLatin1String(kBluezAdapterIface),
                  on ? QStringLiteral("StartDiscovery") : QStringLiteral("StopDiscovery")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        if (w->isError()) {
            m_lastError = w->error().message();
            m_discovering = false;
        }
        w->deleteLater();
        refresh();
    });
}

void BluetoothControl::connectDevice(const QString &path)
{
    if (!m_available || path.isEmpty()) return;
    m_lastError.clear();
    bool isPaired = false;
    for (const QVariant &v : std::as_const(m_devices)) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("path")).toString() == path) {
            isPaired = m.value(QStringLiteral("paired")).toBool();
            break;
        }
    }
    emit changed();

    if (!isPaired) {
        m_pairingPaths.insert(path);
        auto *pw = new QDBusPendingCallWatcher(
            bluezCall(path, QLatin1String(kBluezDeviceIface), QStringLiteral("Pair")), this);
        connect(pw, &QDBusPendingCallWatcher::finished, this, [this, path, pw]() {
            const bool err = pw->isError();
            // Снимаем только свой путь: параллельное сопряжение другого устройства не трогаем
            m_pairingPaths.remove(path);
            if (err) m_lastError = pw->error().message();
            pw->deleteLater();
            if (err) {
                emit changed();
                return;
            }
            setTrustedAndConnect(path);
        });
    } else {
        setTrustedAndConnect(path);
    }
}

void BluetoothControl::setTrustedAndConnect(const QString &path)
{
    bluezCall(path, QLatin1String(kPropsIface), QStringLiteral("Set"),
              { QString::fromLatin1(kBluezDeviceIface), QStringLiteral("Trusted"),
                QVariant::fromValue(QDBusVariant(true)) });

    auto *cw = new QDBusPendingCallWatcher(
        bluezCall(path, QLatin1String(kBluezDeviceIface), QStringLiteral("Connect")), this);
    connect(cw, &QDBusPendingCallWatcher::finished, this, [this, cw]() {
        if (cw->isError()) m_lastError = cw->error().message();
        cw->deleteLater();
        emit changed();
        refresh();
    });
}

void BluetoothControl::disconnectDevice(const QString &path)
{
    if (!m_available || path.isEmpty()) return;
    m_lastError.clear();
    auto *w = new QDBusPendingCallWatcher(
        bluezCall(path, QLatin1String(kBluezDeviceIface), QStringLiteral("Disconnect")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        if (w->isError()) m_lastError = w->error().message();
        w->deleteLater();
        refresh();
    });
}

void BluetoothControl::removeDevice(const QString &path)
{
    if (!m_available || m_adapterPath.isEmpty() || path.isEmpty()) return;
    m_lastError.clear();
    auto *w = new QDBusPendingCallWatcher(
        bluezCall(m_adapterPath, QLatin1String(kBluezAdapterIface), QStringLiteral("RemoveDevice"),
                  { QVariant::fromValue(QDBusObjectPath(path)) }), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        if (w->isError()) m_lastError = w->error().message();
        w->deleteLater();
        refresh();
    });
}

void BluetoothControl::handleRequestConfirmation(const QString &devicePath, uint passkey, const QDBusMessage &msg)
{
    // Подтверждаем только собственное сопряжение или уже спаренное устройство —
    // иначе любое устройство рядом может подсунуть свой passkey
    if (!isOwnPairing(devicePath) && !isPairedDevice(devicePath)) {
        rejectAgentRequest(msg);
        return;
    }
    // Новый запрос при уже висящем подтверждении отклоняем, старый не трогаем
    if (m_hasPendingConfirm) {
        rejectAgentRequest(msg);
        return;
    }

    msg.setDelayedReply(true);
    m_hasPendingConfirm = true;
    m_pendingConfirmMsg = msg;

    QString label = devicePath;
    for (const QVariant &v : std::as_const(m_devices)) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("path")).toString() == devicePath) {
            label = m.value(QStringLiteral("name")).toString();
            break;
        }
    }
    m_confirmDeviceName = label;
    m_confirmPasskey = QString::asprintf("%06u", passkey);
    emit changed();
}

void BluetoothControl::respondConfirmation(bool accept)
{
    if (!m_hasPendingConfirm) return;
    if (accept) {
        QDBusConnection::systemBus().send(m_pendingConfirmMsg.createReply());
    } else {
        QDBusConnection::systemBus().send(m_pendingConfirmMsg.createErrorReply(
            QStringLiteral("org.bluez.Error.Rejected"),
            QStringLiteral("User rejected passkey")));
    }
    m_hasPendingConfirm = false;
    m_confirmDeviceName.clear();
    m_confirmPasskey.clear();
    emit changed();
}

void BluetoothControl::cancelConfirmation()
{
    if (!m_hasPendingConfirm) return;
    respondConfirmation(false);
}
