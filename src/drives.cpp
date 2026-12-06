#include "drives.h"

#include "launcher.h"
#include "notifications.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <utility>

namespace {

constexpr auto kUdisksService = "org.freedesktop.UDisks2";
constexpr auto kUdisksRoot = "/org/freedesktop/UDisks2";
constexpr auto kObjectManagerIface = "org.freedesktop.DBus.ObjectManager";
constexpr auto kPropertiesIface = "org.freedesktop.DBus.Properties";
constexpr auto kBlockIface = "org.freedesktop.UDisks2.Block";
constexpr auto kFilesystemIface = "org.freedesktop.UDisks2.Filesystem";
constexpr auto kDriveIface = "org.freedesktop.UDisks2.Drive";

QString stringValue(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QByteArray>())
        return QString::fromUtf8(value.toByteArray());
    if (value.metaType() == QMetaType::fromType<QDBusObjectPath>())
        return value.value<QDBusObjectPath>().path();
    if (value.canConvert<QString>()) return value.toString();
    return {};
}

QVariantMap readInterfacesArgument(const QDBusArgument &argument)
{
    QVariantMap interfaces;
    argument.beginMap();
    while (!argument.atEnd()) {
        argument.beginMapEntry();
        QString iface;
        QVariantMap properties;
        argument >> iface;
        argument >> properties;
        argument.endMapEntry();
        interfaces.insert(iface, properties);
    }
    argument.endMap();
    return interfaces;
}

QVariantMap readInterfaces(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QVariantMap>())
        return value.toMap();
    if (value.metaType() != QMetaType::fromType<QDBusArgument>())
        return {};
    return readInterfacesArgument(value.value<QDBusArgument>());
}

QVariantMap readChangedProperties(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QVariantMap>())
        return value.toMap();

    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        QVariantMap properties;
        const QDBusArgument argument = value.value<QDBusArgument>();
        argument.beginMap();
        while (!argument.atEnd()) {
            argument.beginMapEntry();
            QString key;
            QVariant property;
            argument >> key >> property;
            argument.endMapEntry();
            properties.insert(key, property);
        }
        argument.endMap();
        return properties;
    }
    return {};
}

} // namespace

Drives::Drives(QObject *parent)
    : QObject(parent)
{
    Notifications *notifications = Notifications::instance();
    connect(notifications, &Notifications::actionInvoked, this, [this](uint id, const QString &key) {
        if (!m_pendingActions.contains(id)) return;
        const QString objectPath = m_pendingActions.take(id);
        if (key == QLatin1String("open")) open(objectPath);
        else if (key == QLatin1String("ignore"))
            Notifications::instance()->dismiss(id);
    });
    connect(notifications, &Notifications::notificationClosed, this, [this](uint id, uint) {
        m_pendingActions.remove(id);
    });
}

Drives::~Drives() = default;

bool Drives::start()
{
    if (m_started) return m_available;
    m_started = true;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return false;

    m_watcher = new QDBusServiceWatcher(QString::fromLatin1(kUdisksService), bus,
                                        QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) {
                if (newOwner.isEmpty()) {
                    m_subscribed = false;
                    m_querying.clear();
                    clearPropertySubscriptions();
                    m_available = false;
                    emit changed();
                    return;
                }
                subscribe();
            });

    QDBusConnectionInterface *iface = bus.interface();
    if (iface && iface->isServiceRegistered(QString::fromLatin1(kUdisksService)))
        subscribe();
    return true;
}

void Drives::subscribe()
{
    if (m_subscribed) return;

    QDBusConnection bus = QDBusConnection::systemBus();
    const bool added = bus.connect(QString::fromLatin1(kUdisksService), QString::fromLatin1(kUdisksRoot),
                                   QString::fromLatin1(kObjectManagerIface),
                                   QStringLiteral("InterfacesAdded"),
                                   this, SLOT(onInterfacesAdded(QDBusMessage)));
    const bool removed = bus.connect(QString::fromLatin1(kUdisksService), QString::fromLatin1(kUdisksRoot),
                                     QString::fromLatin1(kObjectManagerIface),
                                     QStringLiteral("InterfacesRemoved"),
                                     this, SLOT(onInterfacesRemoved(QDBusMessage)));
    if (!added && !removed) return;

    m_subscribed = true;
    m_available = true;
    emit changed();
    refresh();
}

void Drives::subscribeProperties(const QString &objectPath)
{
    if (objectPath.isEmpty() || m_propertySubscriptions.contains(objectPath)) return;

    const bool connected = QDBusConnection::systemBus().connect(
        QString::fromLatin1(kUdisksService), objectPath, QString::fromLatin1(kPropertiesIface),
        QStringLiteral("PropertiesChanged"), this, SLOT(onPropertiesChanged(QDBusMessage)));
    if (connected) m_propertySubscriptions.insert(objectPath);
}

void Drives::unsubscribeProperties(const QString &objectPath)
{
    if (!m_propertySubscriptions.remove(objectPath)) return;
    QDBusConnection::systemBus().disconnect(
        QString::fromLatin1(kUdisksService), objectPath, QString::fromLatin1(kPropertiesIface),
        QStringLiteral("PropertiesChanged"), this, SLOT(onPropertiesChanged(QDBusMessage)));
}

void Drives::clearPropertySubscriptions()
{
    const QSet<QString> paths = m_propertySubscriptions;
    m_propertySubscriptions.clear();
    for (const QString &path : paths) {
        QDBusConnection::systemBus().disconnect(
            QString::fromLatin1(kUdisksService), path, QString::fromLatin1(kPropertiesIface),
            QStringLiteral("PropertiesChanged"), this, SLOT(onPropertiesChanged(QDBusMessage)));
    }
}

void Drives::refresh()
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kUdisksService), QString::fromLatin1(kUdisksRoot),
        QString::fromLatin1(kObjectManagerIface), QStringLiteral("GetManagedObjects"));

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]() {
        const QDBusMessage reply = watcher->reply();
        watcher->deleteLater();
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return;

        const QVariant first = reply.arguments().first();
        if (first.metaType() != QMetaType::fromType<QDBusArgument>()) return;

        const QDBusArgument argument = first.value<QDBusArgument>();
        argument.beginMap();
        while (!argument.atEnd()) {
            argument.beginMapEntry();
            QDBusObjectPath objectPath;
            argument >> objectPath;
            const QVariantMap interfaces = readInterfacesArgument(argument);
            argument.endMapEntry();
            handleObject(objectPath.path(), interfaces, false);
        }
        argument.endMap();
    });
}

void Drives::handleObject(const QString &objectPath, const QVariantMap &interfaces, bool notifyInsert)
{
    if (!interfaces.contains(QString::fromLatin1(kFilesystemIface))) return;

    const QVariantMap block = interfaces.value(QString::fromLatin1(kBlockIface)).toMap();
    const QVariantMap filesystem = interfaces.value(QString::fromLatin1(kFilesystemIface)).toMap();
    if (block.value(QStringLiteral("HintIgnore")).toBool()) return;

    const QString drivePath = block.value(QStringLiteral("Drive")).value<QDBusObjectPath>().path();
    if (drivePath.isEmpty()) return; // loop-устройства и образы без физического диска
    if (m_entries.contains(objectPath) || m_querying.contains(objectPath)) return;

    queryDrive(objectPath, block, filesystem, drivePath, notifyInsert);
}

void Drives::queryDrive(const QString &objectPath,
                        const QVariantMap &blockProperties,
                        const QVariantMap &filesystemProperties,
                        const QString &drivePath,
                        bool notifyInsert)
{
    m_querying.insert(objectPath);

    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kUdisksService), drivePath, QString::fromLatin1(kPropertiesIface),
        QStringLiteral("GetAll"));
    message << QString::fromLatin1(kDriveIface);

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, watcher, objectPath, blockProperties, filesystemProperties, notifyInsert]() {
                m_querying.remove(objectPath);
                QDBusPendingReply<QVariantMap> reply = *watcher;
                watcher->deleteLater();
                if (reply.isError()) return;

                const QVariantMap driveProperties = reply.value();
                if (!shouldOfferMount(driveProperties, blockProperties)) return;
                addDevice(objectPath, blockProperties, filesystemProperties, driveProperties, notifyInsert);
            });
}

void Drives::addDevice(const QString &objectPath,
                       const QVariantMap &blockProperties,
                       const QVariantMap &filesystemProperties,
                       const QVariantMap &,
                       bool notifyInsert)
{
    if (m_entries.contains(objectPath)) return;

    QVariantMap entry;
    entry.insert(QStringLiteral("path"), objectPath);
    entry.insert(QStringLiteral("drivePath"),
                 blockProperties.value(QStringLiteral("Drive")).value<QDBusObjectPath>().path());
    entry.insert(QStringLiteral("label"), driveLabel(blockProperties, objectPath));
    entry.insert(QStringLiteral("device"), deviceBaseName(blockProperties.value(QStringLiteral("Device"))));
    entry.insert(QStringLiteral("mountPoint"),
                 firstMountPoint(filesystemProperties.value(QStringLiteral("MountPoints"))));
    entry.insert(QStringLiteral("size"), blockProperties.value(QStringLiteral("Size")));
    entry.insert(QStringLiteral("id"), stringValue(blockProperties.value(QStringLiteral("Id"))));
    m_entries.insert(objectPath, entry);
    subscribeProperties(objectPath);
    rebuildDevices();

    if (!m_notified.contains(objectPath)) {
        m_notified.insert(objectPath);
        if (notifyInsert) notifyInserted(objectPath, entry.value(QStringLiteral("label")).toString());
    }
}

void Drives::notifyInserted(const QString &objectPath, const QString &label)
{
    const uint id = Notifications::instance()->receiveNotification(
        QStringLiteral("Tessera"), 0, QStringLiteral("drive-removable-media"),
        notificationSummary(label),
        QStringLiteral("Нажмите «Открыть», чтобы подключить и открыть диск"),
        { QStringLiteral("open"), QStringLiteral("Открыть"),
          QStringLiteral("ignore"), QStringLiteral("Игнорировать") },
        {}, 0);
    if (id > 0) m_pendingActions.insert(id, objectPath);
}

void Drives::open(const QString &objectPath)
{
    if (!m_entries.contains(objectPath)) return;

    const QVariantMap entry = m_entries.value(objectPath);
    const QString mounted = firstMountPoint(entry.value(QStringLiteral("mountPoint")));
    if (!mounted.isEmpty()) {
        Launcher::instance()->openPath(mounted);
        return;
    }

    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kUdisksService), objectPath,
        QString::fromLatin1(kFilesystemIface), QStringLiteral("Mount"));
    message << QVariantMap{};

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message, 30000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, objectPath]() {
        QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            if (isMountRetryError(reply.error().name())) {
                retryMountWithCurrentMountPoint(objectPath, reply.error().message());
                return;
            }
            showError(QStringLiteral("Не удалось подключить диск"), reply.error().message());
            return;
        }

        const QString mountPoint = reply.value();
        if (m_entries.contains(objectPath)) {
            QVariantMap entry = m_entries.value(objectPath);
            entry.insert(QStringLiteral("mountPoint"), mountPoint);
            entry.insert(QStringLiteral("mountPoints"), QStringList{ mountPoint });
            m_entries.insert(objectPath, entry);
            rebuildDevices();
        }
        if (!mountPoint.isEmpty()) Launcher::instance()->openPath(mountPoint);
    });
}

void Drives::retryMountWithCurrentMountPoint(const QString &objectPath,
                                             const QString &originalError)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kUdisksService), objectPath,
        QString::fromLatin1(kPropertiesIface), QStringLiteral("Get"));
    message << QString::fromLatin1(kFilesystemIface) << QStringLiteral("MountPoints");

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, watcher, objectPath, originalError]() {
                const QDBusPendingReply<QDBusVariant> reply = *watcher;
                watcher->deleteLater();

                const QString mountPoint = reply.isError()
                    ? QString() : firstMountPoint(reply.value().variant());
                if (mountPoint.isEmpty()) {
                    showError(QStringLiteral("Не удалось подключить диск"), originalError);
                    return;
                }

                if (m_entries.contains(objectPath)) {
                    QVariantMap entry = m_entries.value(objectPath);
                    entry.insert(QStringLiteral("mountPoint"), mountPoint);
                    entry.insert(QStringLiteral("mountPoints"), QStringList{ mountPoint });
                    m_entries.insert(objectPath, entry);
                    rebuildDevices();
                }
                Launcher::instance()->openPath(mountPoint);
            });
}

void Drives::unmount(const QString &objectPath)
{
    if (!m_entries.contains(objectPath)) return;

    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kUdisksService), objectPath,
        QString::fromLatin1(kFilesystemIface), QStringLiteral("Unmount"));
    message << QVariantMap{};

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message, 30000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, objectPath]() {
        QDBusPendingReply<> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            showError(QStringLiteral("Не удалось отключить диск"), reply.error().message());
            return;
        }
        if (m_entries.contains(objectPath)) {
            QVariantMap entry = m_entries.value(objectPath);
            entry.insert(QStringLiteral("mountPoint"), QString());
            entry.insert(QStringLiteral("mountPoints"), QStringList{});
            m_entries.insert(objectPath, entry);
            rebuildDevices();
        }
    });
}

void Drives::eject(const QString &objectPath)
{
    QString target = objectPath;
    if (m_entries.contains(objectPath)) {
        const QString drivePath = m_entries.value(objectPath).value(QStringLiteral("drivePath")).toString();
        if (!drivePath.isEmpty()) target = drivePath;
    } else if (!objectPath.startsWith(QStringLiteral("/org/freedesktop/UDisks2/drives/"))) {
        unmount(objectPath);
        return;
    }

    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kUdisksService), target,
        QString::fromLatin1(kDriveIface), QStringLiteral("Eject"));
    message << QVariantMap{};

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message, 30000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, objectPath]() {
        QDBusPendingReply<> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            showError(QStringLiteral("Не удалось извлечь диск"), reply.error().message());
            return;
        }
        unsubscribeProperties(objectPath);
        m_entries.remove(objectPath);
        m_notified.remove(objectPath);
        rebuildDevices();
    });
}

void Drives::onInterfacesAdded(const QDBusMessage &message)
{
    if (message.arguments().size() < 2) return;
    const QString objectPath = message.arguments().at(0).value<QDBusObjectPath>().path();
    const QVariantMap interfaces = readInterfaces(message.arguments().at(1));
    handleObject(objectPath, interfaces, true);
}

void Drives::onInterfacesRemoved(const QDBusMessage &message)
{
    if (message.arguments().size() < 2) return;
    const QString objectPath = message.arguments().at(0).value<QDBusObjectPath>().path();
    const QStringList interfaces = message.arguments().at(1).toStringList();
    if (!interfaces.contains(QString::fromLatin1(kFilesystemIface))) return;

    unsubscribeProperties(objectPath);
    m_entries.remove(objectPath);
    m_notified.remove(objectPath);
    rebuildDevices();
}

void Drives::onPropertiesChanged(const QDBusMessage &message)
{
    if (message.arguments().size() < 2) return;

    const QString interfaceName = message.arguments().at(0).toString();
    if (interfaceName != QLatin1String(kFilesystemIface)
        && interfaceName != QLatin1String(kBlockIface))
        return;

    const QString objectPath = message.path();
    if (!m_entries.contains(objectPath)) return;

    const QVariantMap changed = readChangedProperties(message.arguments().at(1));
    if (changed.isEmpty()) return;

    const QVariantMap before = m_entries.value(objectPath);
    const QVariantMap after = applyPropertiesChange(before, interfaceName, changed);
    if (after == before) return;

    m_entries.insert(objectPath, after);
    rebuildDevices();
}

void Drives::rebuildDevices()
{
    QVariantList devices;
    devices.reserve(m_entries.size());
    for (const QVariantMap &entry : std::as_const(m_entries)) devices.append(entry);

    std::sort(devices.begin(), devices.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("label")).toString().localeAwareCompare(
                   b.toMap().value(QStringLiteral("label")).toString()) < 0;
    });

    m_devices = devices;
    emit changed();
}

void Drives::showError(const QString &summary, const QString &body)
{
    Notifications::instance()->receiveNotification(
        QStringLiteral("Tessera"), 0, QStringLiteral("dialog-error"),
        summary, body, {}, {}, 6000);
}

bool Drives::isRemovableDrive(const QVariantMap &driveProperties)
{
    const QString bus = driveProperties.value(QStringLiteral("ConnectionBus")).toString().trimmed().toLower();
    if (bus == QLatin1String("usb") || bus == QLatin1String("sdio")
        || bus == QLatin1String("mmc") || bus == QLatin1String("ieee1394"))
        return true;
    if (driveProperties.value(QStringLiteral("Removable")).toBool()) return true;
    // Оптические приводы UDisks2 обычно помечает Ejectable, но не Removable.
    return driveProperties.value(QStringLiteral("Optical")).toBool()
        && driveProperties.value(QStringLiteral("Ejectable")).toBool();
}

bool Drives::shouldOfferMount(const QVariantMap &driveProperties,
                              const QVariantMap &blockProperties)
{
    if (!isRemovableDrive(driveProperties)) return false;
    if (blockProperties.value(QStringLiteral("HintIgnore")).toBool()) return false;
    if (blockProperties.value(QStringLiteral("HintSystem")).toBool()) return false;
    return true;
}

QString Drives::firstMountPoint(const QVariant &mountPoints)
{
    if (!mountPoints.isValid()) return {};

    const QMetaType type = mountPoints.metaType();
    if (type == QMetaType::fromType<QString>())
        return mountPoints.toString();
    if (type == QMetaType::fromType<QByteArray>()) {
        const QByteArray bytes = mountPoints.toByteArray();
        return bytes.isEmpty() ? QString() : QString::fromUtf8(bytes);
    }
    if (type == QMetaType::fromType<QStringList>()) {
        const QStringList list = mountPoints.toStringList();
        return list.isEmpty() ? QString() : list.first();
    }
    if (type == QMetaType::fromType<QVariantList>()) {
        for (const QVariant &item : mountPoints.toList()) {
            const QString path = firstMountPoint(item);
            if (!path.isEmpty()) return path;
        }
        return {};
    }
    if (type == QMetaType::fromType<QDBusArgument>()) {
        const QDBusArgument argument = mountPoints.value<QDBusArgument>();
        const QString signature = argument.currentSignature();
        if (signature == QLatin1String("ay")) {
            QByteArray bytes;
            argument >> bytes;
            return QString::fromUtf8(bytes);
        }
        if (signature == QLatin1String("aay")) {
            QString path;
            argument.beginArray();
            while (!argument.atEnd()) {
                QByteArray bytes;
                argument >> bytes;
                if (path.isEmpty() && !bytes.isEmpty()) path = QString::fromUtf8(bytes);
            }
            argument.endArray();
            return path;
        }
    }
    return {};
}

QString Drives::driveLabel(const QVariantMap &blockProperties, const QString &objectPath)
{
    QString label = blockProperties.value(QStringLiteral("IdLabel")).toString().trimmed();
    if (label.isEmpty()) label = deviceBaseName(blockProperties.value(QStringLiteral("Device")));
    if (label.isEmpty() && !objectPath.isEmpty()) label = objectPath.section(QLatin1Char('/'), -1);
    if (label.isEmpty()) label = QStringLiteral("Съёмный диск");
    return label;
}

QString Drives::notificationSummary(const QString &label)
{
    const QString clean = label.trimmed().isEmpty() ? QStringLiteral("Съёмный диск") : label.trimmed();
    return QStringLiteral("Подключён диск %1").arg(clean);
}

QString Drives::deviceBaseName(const QVariant &device)
{
    const QString path = stringValue(device).trimmed();
    return path.isEmpty() ? QString() : QFileInfo(path).fileName();
}

bool Drives::isMountRetryError(const QString &errorName)
{
    const QString name = errorName.trimmed().toLower();
    return name.endsWith(QLatin1String("alreadymounted"))
        || name.endsWith(QLatin1String("notmounted"));
}

QVariantMap Drives::applyPropertiesChange(const QVariantMap &entry,
                                          const QString &interfaceName,
                                          const QVariantMap &changedProperties)
{
    QVariantMap updated = entry;

    if (interfaceName == QLatin1String(kFilesystemIface)) {
        if (changedProperties.contains(QStringLiteral("MountPoints"))) {
            const QString mountPoint =
                firstMountPoint(changedProperties.value(QStringLiteral("MountPoints")));
            updated.insert(QStringLiteral("mountPoint"), mountPoint);
            updated.insert(QStringLiteral("mountPoints"),
                           mountPoint.isEmpty() ? QStringList{} : QStringList{ mountPoint });
        }
    } else if (interfaceName == QLatin1String(kBlockIface)) {
        if (changedProperties.contains(QStringLiteral("Size")))
            updated.insert(QStringLiteral("size"), changedProperties.value(QStringLiteral("Size")));
        if (changedProperties.contains(QStringLiteral("Id")))
            updated.insert(QStringLiteral("id"),
                           stringValue(changedProperties.value(QStringLiteral("Id"))));
        if (changedProperties.contains(QStringLiteral("IdLabel"))) {
            QVariantMap block;
            block.insert(QStringLiteral("IdLabel"),
                         changedProperties.value(QStringLiteral("IdLabel")));
            block.insert(QStringLiteral("Device"), entry.value(QStringLiteral("device")));
            updated.insert(QStringLiteral("label"),
                           driveLabel(block, entry.value(QStringLiteral("path")).toString()));
        }
    }

    return updated;
}
