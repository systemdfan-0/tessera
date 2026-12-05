#include "statusnotifier.h"
#include "toplevels.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QMutexLocker>
#include <QUrl>
#include <QtEndian>
#include <algorithm>
#include <cstring>

namespace {

constexpr auto kWatcherService = "org.kde.StatusNotifierWatcher";
constexpr auto kWatcherPath = "/StatusNotifierWatcher";
constexpr auto kWatcherIface = "org.kde.StatusNotifierWatcher";
constexpr auto kItemIface = "org.kde.StatusNotifierItem";
constexpr auto kPropsIface = "org.freedesktop.DBus.Properties";

// QDBusConnectionInterface::registerService() — синхронная обёртка над
// org.freedesktop.DBus.RequestName, асинхронного RegisterService в D-Bus нет.
// Поэтому зовём RequestName напрямую с теми же флагами (см. dbus-shared.h).
constexpr uint kNameFlagAllowReplacement = 0x1;
constexpr uint kNameFlagReplaceExisting = 0x2;
constexpr uint kNameFlagDoNotQueue = 0x4;
constexpr uint kRequestNameReplyPrimaryOwner = 1;
constexpr uint kRequestNameReplyInQueue = 2;
constexpr uint kRequestNameReplyAlreadyOwner = 4;

QImage pickBestPixmap(const SniPixmapList &list)
{
    QImage best;
    int bestArea = -1;
    for (const SniPixmap &sp : list) {
        if (sp.width <= 0 || sp.height <= 0) continue;
        const int area = sp.width * sp.height;
        // Выбираем иконку ближе к целевому размеру панели (около 24-64px)
        const bool better = best.isNull()
                         || (best.width() < 24 && area > bestArea)
                         || (sp.width >= 24 && (best.width() < 24 || area < bestArea));
        if (better) {
            QImage img = StatusNotifier::decodeArgbPixmap(sp.width, sp.height, sp.data);
            if (!img.isNull()) {
                best = img;
                bestArea = area;
            }
        }
    }
    return best;
}

} // namespace

const QDBusArgument &operator>>(const QDBusArgument &arg, SniPixmap &pix)
{
    arg.beginStructure();
    arg >> pix.width >> pix.height >> pix.data;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const SniPixmap &pix)
{
    arg.beginStructure();
    arg << pix.width << pix.height << pix.data;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, SniToolTip &tip)
{
    arg.beginStructure();
    arg >> tip.iconName >> tip.iconPixmap >> tip.title >> tip.description;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const SniToolTip &tip)
{
    arg.beginStructure();
    arg << tip.iconName << tip.iconPixmap << tip.title << tip.description;
    arg.endStructure();
    return arg;
}

StatusNotifierWatcherAdaptor::StatusNotifierWatcherAdaptor(StatusNotifier *owner)
    : QDBusAbstractAdaptor(owner)
    , m_owner(owner)
{
}

QStringList StatusNotifierWatcherAdaptor::RegisteredStatusNotifierItems() const
{
    return m_owner ? m_owner->registeredItems() : QStringList{};
}

bool StatusNotifierWatcherAdaptor::IsStatusNotifierHostRegistered() const
{
    return m_owner ? m_owner->isHostRegistered() : false;
}

void StatusNotifierWatcherAdaptor::RegisterStatusNotifierItem(const QString &service, const QDBusMessage &message)
{
    if (m_owner)
        m_owner->registerItemFromDbus(service, message.service());
}

void StatusNotifierWatcherAdaptor::RegisterStatusNotifierHost(const QString &service)
{
    if (m_owner)
        m_owner->registerHostFromDbus(service);
}

StatusNotifierImageProvider::StatusNotifierImageProvider(StatusNotifier *owner)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_owner(owner)
{
}

QImage StatusNotifierImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    if (!m_owner) return {};
    const QString rawKey = id.section(QLatin1Char('?'), 0, 0);
    const QString key = QUrl::fromPercentEncoding(rawKey.toUtf8());
    QImage img = m_owner->imageForKey(key);
    if (img.isNull()) return {};
    if (requestedSize.isValid() && !requestedSize.isEmpty())
        img = img.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (size) *size = img.size();
    return img;
}

StatusNotifier::StatusNotifier(QObject *parent)
    : QAbstractListModel(parent)
{
    qDBusRegisterMetaType<SniPixmap>();
    qDBusRegisterMetaType<SniPixmapList>();
    qDBusRegisterMetaType<SniToolTip>();
}

StatusNotifier::~StatusNotifier()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (m_ownsWatcher && bus.isConnected()) {
        bus.unregisterService(QLatin1String(kWatcherService));
        bus.unregisterObject(QLatin1String(kWatcherPath));
    }
}

int StatusNotifier::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant StatusNotifier::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) return {};
    QMutexLocker lock(&m_imgMutex);
    const Entry &e = m_entries.at(index.row());
    switch (role) {
    case ServiceKeyRole: return e.key;
    case IdRole: return e.itemId;
    case TitleRole: return e.title.isEmpty() ? e.itemId : e.title;
    case StatusRole: return e.status;
    case IconSourceRole:
        if (!e.pixmap.isNull()) {
            return QStringLiteral("image://sni/")
                 + QString::fromUtf8(QUrl::toPercentEncoding(e.key))
                 + QStringLiteral("?v=") + QString::number(e.revision);
        }
        return e.iconName;
    case ToolTipRole: return e.tooltip.isEmpty() ? (e.title.isEmpty() ? e.itemId : e.title) : e.tooltip;
    default: return {};
    }
}

QHash<int, QByteArray> StatusNotifier::roleNames() const
{
    return {
        { ServiceKeyRole, "serviceKey" },
        { IdRole, "itemId" },
        { TitleRole, "title" },
        { StatusRole, "status" },
        { IconSourceRole, "iconSource" },
        { ToolTipRole, "tooltip" }
    };
}

QStringList StatusNotifier::registeredItems() const
{
    QStringList out;
    out.reserve(m_entries.size());
    for (const Entry &e : m_entries)
        out.append(e.key);
    return out;
}

StatusNotifier::ServiceTarget StatusNotifier::parseServiceAndPath(const QString &raw, const QString &callerService)
{
    const QString s = raw.trimmed();
    if (s.isEmpty())
        return { callerService, QStringLiteral("/StatusNotifierItem") };
    if (s.startsWith(QLatin1Char('/')))
        return { callerService, s };
    const int slash = s.indexOf(QLatin1Char('/'));
    if (slash > 0)
        return { s.left(slash), s.mid(slash) };
    return { s, QStringLiteral("/StatusNotifierItem") };
}

QImage StatusNotifier::decodeArgbPixmap(int w, int h, const QByteArray &networkArgb)
{
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return {};
    const qint64 expected = static_cast<qint64>(w) * h * 4;
    if (networkArgb.size() < expected) return {};

    QImage img(w, h, QImage::Format_ARGB32);
    const uchar *src = reinterpret_cast<const uchar *>(networkArgb.constData());
    for (int y = 0; y < h; ++y) {
        QRgb *dst = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const uchar a = src[0];
            const uchar r = src[1];
            const uchar g = src[2];
            const uchar b = src[3];
            dst[x] = qRgba(r, g, b, a);
            src += 4;
        }
    }
    return img;
}

QImage StatusNotifier::imageForKey(const QString &key) const
{
    QMutexLocker lock(&m_imgMutex);
    const int idx = indexOfKey(key);
    return idx >= 0 ? m_entries.at(idx).pixmap : QImage{};
}

bool StatusNotifier::startService()
{
    if (m_active) return true;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return false;

    if (!m_busWatcher) {
        m_busWatcher = new QDBusServiceWatcher(this);
        m_busWatcher->setConnection(bus);
        m_busWatcher->setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
        connect(m_busWatcher, &QDBusServiceWatcher::serviceOwnerChanged,
                this, &StatusNotifier::onServiceOwnerChanged);
    }

    m_active = true;
    emit activeChanged();

    const bool inTessera = Toplevels::isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP"));
    QDBusConnectionInterface *iface = bus.interface();
    if (!iface) {
        becomeHost();
        return true;
    }

    // Проверяем владельца watcher-имени асинхронно, не блокируя GUI-поток
    auto *w = new QDBusPendingCallWatcher(
        iface->asyncCall(QStringLiteral("NameHasOwner"), QLatin1String(kWatcherService)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, inTessera]() {
        const QDBusPendingReply<bool> reply = *w;
        w->deleteLater();
        const bool watcherBusy = !reply.isError() && reply.value();
        if (!watcherBusy || inTessera)
            becomeWatcher(inTessera);
        else
            becomeHost();
    });
    return true;
}

void StatusNotifier::becomeWatcher(bool inTesseraSession)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusConnectionInterface *iface = bus.interface();
    if (!iface) {
        becomeHost();
        return;
    }
    if (m_ownsWatcher) return;

    if (!m_adaptor)
        m_adaptor = new StatusNotifierWatcherAdaptor(this);
    if (!bus.registerObject(QLatin1String(kWatcherPath), this)) {
        becomeHost();
        return;
    }

    const uint flags = kNameFlagDoNotQueue
        | kNameFlagAllowReplacement
        | (inTesseraSession ? kNameFlagReplaceExisting : 0u);
    auto *w = new QDBusPendingCallWatcher(
        iface->asyncCall(QStringLiteral("RequestName"), QLatin1String(kWatcherService),
                         QVariant::fromValue(flags)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        const QDBusPendingReply<uint> reply = *w;
        w->deleteLater();
        const uint code = reply.isError() ? 0u : reply.value();
        // Как и registerService(): владение или очередь считаются успехом
        const bool owned = code == kRequestNameReplyPrimaryOwner
                        || code == kRequestNameReplyAlreadyOwner
                        || code == kRequestNameReplyInQueue;
        if (owned) {
            m_ownsWatcher = true;
            return;
        }
        QDBusConnection::sessionBus().unregisterObject(QLatin1String(kWatcherPath));
        becomeHost();
    });
}

void StatusNotifier::becomeHost()
{
    if (m_hostStarted) return;
    m_hostStarted = true;

    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString hostName = QStringLiteral("org.kde.StatusNotifierHost-%1").arg(QCoreApplication::applicationPid());

    auto finish = [this, hostName]() {
        QDBusConnection bus = QDBusConnection::sessionBus();
        bus.asyncCall(QDBusMessage::createMethodCall(
            QLatin1String(kWatcherService), QLatin1String(kWatcherPath), QLatin1String(kWatcherIface),
            QStringLiteral("RegisterStatusNotifierHost")) << hostName);
        bus.connect(QLatin1String(kWatcherService), QLatin1String(kWatcherPath), QLatin1String(kWatcherIface),
                    QStringLiteral("StatusNotifierItemRegistered"), this, SLOT(onExternalItemRegistered(QString)));
        bus.connect(QLatin1String(kWatcherService), QLatin1String(kWatcherPath), QLatin1String(kWatcherIface),
                    QStringLiteral("StatusNotifierItemUnregistered"), this, SLOT(onExternalItemUnregistered(QString)));
        syncWatcherItems(QLatin1String(kWatcherService));
    };

    QDBusConnectionInterface *iface = bus.interface();
    if (!iface) {
        finish();
        return;
    }
    // Регистрируем host-имя асинхронно; ошибка имени не должна мешать подключиться к watcher
    auto *w = new QDBusPendingCallWatcher(
        iface->asyncCall(QStringLiteral("RequestName"), hostName,
                         QVariant::fromValue(kNameFlagDoNotQueue)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [finish, w]() {
        w->deleteLater();
        finish();
    });
}

void StatusNotifier::syncWatcherItems(const QString &watcherService)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        watcherService, QLatin1String(kWatcherPath), QLatin1String(kPropsIface), QStringLiteral("Get"));
    msg << QString::fromLatin1(kWatcherIface) << QStringLiteral("RegisteredStatusNotifierItems");
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        QDBusPendingReply<QVariant> r = *w;
        w->deleteLater();
        if (r.isError()) return;
        const QStringList items = r.value().toStringList();
        for (const QString &raw : items)
            addOrRefreshTarget(parseServiceAndPath(raw));
    });
}

void StatusNotifier::registerItemFromDbus(const QString &serviceOrPath, const QString &callerService)
{
    const ServiceTarget target = parseServiceAndPath(serviceOrPath, callerService);
    if (target.service.isEmpty()) return;
    addOrRefreshTarget(target);
    if (m_adaptor)
        emit m_adaptor->StatusNotifierItemRegistered(target.key());
}

void StatusNotifier::registerHostFromDbus(const QString &)
{
    m_hostRegistered = true;
    if (m_adaptor) emit m_adaptor->StatusNotifierHostRegistered();
}

void StatusNotifier::onExternalItemRegistered(const QString &service)
{
    addOrRefreshTarget(parseServiceAndPath(service));
}

void StatusNotifier::onExternalItemUnregistered(const QString &service)
{
    removeByKey(parseServiceAndPath(service).key());
}

void StatusNotifier::onServiceOwnerChanged(const QString &serviceName, const QString &, const QString &newOwner)
{
    if (newOwner.isEmpty())
        removeByService(serviceName);
}

void StatusNotifier::onItemSignal()
{
    QString service;
    QString path;
    if (calledFromDBus()) {
        const QDBusMessage msg = message();
        service = msg.service();
        path = msg.path();
    }

    // Обновляем только тот элемент, который прислал сигнал
    if (!path.isEmpty()) {
        int match = -1;
        int pathMatches = 0;
        for (int i = 0; i < m_entries.size(); ++i) {
            const Entry &e = m_entries.at(i);
            if (e.path != path) continue;
            ++pathMatches;
            if (e.service == service) { match = i; break; }
            if (match < 0) match = i;
        }
        // Одинаковый путь у разных сервисов: без точного совпадения не угадываем
        if (match >= 0 && (m_entries.at(match).service == service || pathMatches == 1)) {
            const Entry &e = m_entries.at(match);
            fetchItemProperties({ e.service, e.path });
            return;
        }
    }

    if (!service.isEmpty()) {
        bool refreshed = false;
        for (const Entry &e : std::as_const(m_entries)) {
            if (e.service == service) {
                fetchItemProperties({ e.service, e.path });
                refreshed = true;
            }
        }
        if (refreshed) return;
    }

    // Резервный путь: D-Bus не дал контекст сообщения — обновляем всё
    for (const Entry &e : std::as_const(m_entries))
        fetchItemProperties({ e.service, e.path });
}

void StatusNotifier::addOrRefreshTarget(const ServiceTarget &target)
{
    if (target.service.isEmpty()) return;
    m_liveKeys.insert(target.key());

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (m_busWatcher && !m_busWatcher->watchedServices().contains(target.service))
        m_busWatcher->addWatchedService(target.service);

    // Подписываемся на сигналы ровно один раз на service+path
    if (!m_connectedKeys.contains(target.key())) {
        m_connectedKeys.insert(target.key());
        for (const char *sig : { "NewIcon", "NewTitle", "NewStatus", "NewToolTip" }) {
            bus.connect(target.service, target.path, QLatin1String(kItemIface),
                        QLatin1String(sig), this, SLOT(onItemSignal()));
        }
    }
    fetchItemProperties(target);
}

void StatusNotifier::fetchItemProperties(const ServiceTarget &target)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        target.service, target.path, QLatin1String(kPropsIface), QStringLiteral("GetAll"));
    msg << QString::fromLatin1(kItemIface);

    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, target, w]() {
        QDBusPendingReply<QVariantMap> r = *w;
        w->deleteLater();
        if (r.isError()) return;

        const QVariantMap props = r.value();
        const QString itemId = props.value(QStringLiteral("Id")).toString();
        const QString title = props.value(QStringLiteral("Title")).toString();
        const QString status = props.value(QStringLiteral("Status"), QStringLiteral("Active")).toString();
        const QString iconName = props.value(QStringLiteral("IconName")).toString();

        QImage pix;
        if (props.contains(QStringLiteral("IconPixmap"))) {
            const QVariant v = props.value(QStringLiteral("IconPixmap"));
            const SniPixmapList list = qdbus_cast<SniPixmapList>(v);
            pix = pickBestPixmap(list);
        }

        QString tooltip;
        if (props.contains(QStringLiteral("ToolTip"))) {
            const SniToolTip tt = qdbus_cast<SniToolTip>(props.value(QStringLiteral("ToolTip")));
            if (!tt.title.isEmpty()) tooltip = tt.title;
        }

        // Пока ждали GetAll, элемент могли удалить — не воскрешаем его
        if (!m_liveKeys.contains(target.key()))
            return;

        QMutexLocker lock(&m_imgMutex);
        const int idx = indexOfKey(target.key());
        if (idx < 0) {
            Entry e;
            e.key = target.key();
            e.service = target.service;
            e.path = target.path;
            e.itemId = itemId;
            e.title = title;
            e.status = status;
            e.iconName = iconName;
            e.tooltip = tooltip;
            e.pixmap = pix;
            const int row = m_entries.size();
            lock.unlock();
            beginInsertRows({}, row, row);
            {
                QMutexLocker l2(&m_imgMutex);
                m_entries.append(e);
            }
            endInsertRows();
            emit countChanged();
        } else {
            Entry &e = m_entries[idx];
            e.itemId = itemId;
            e.title = title;
            e.status = status;
            e.iconName = iconName;
            e.tooltip = tooltip;
            e.pixmap = pix;
            e.revision++;
            lock.unlock();
            const QModelIndex mi = index(idx, 0);
            emit dataChanged(mi, mi);
        }
    });
}

void StatusNotifier::removeByService(const QString &service)
{
    QStringList keys;
    for (const Entry &e : std::as_const(m_entries)) {
        if (e.service == service) keys.append(e.key);
    }
    // Учитываем и элементы, для которых GetAll ещё в полёте
    for (const QString &liveKey : std::as_const(m_liveKeys)) {
        const int slash = liveKey.indexOf(QLatin1Char('/'));
        if (slash > 0 && liveKey.left(slash) == service && !keys.contains(liveKey))
            keys.append(liveKey);
    }
    for (const QString &k : keys)
        removeByKey(k);
}

void StatusNotifier::removeByKey(const QString &key)
{
    const int idx = indexOfKey(key);
    if (idx < 0) {
        // Элемент ещё не успел появиться (GetAll в полёте), но могли остаться подписки
        m_liveKeys.remove(key);
        const int slash = key.indexOf(QLatin1Char('/'));
        const QString service = slash > 0 ? key.left(slash) : QString();
        const QString path = slash > 0 ? key.mid(slash) : QString();
        disconnectItemSignals(service, path);
        if (!service.isEmpty() && m_busWatcher) {
            bool serviceStillUsed = false;
            for (const QString &liveKey : std::as_const(m_liveKeys)) {
                const int liveSlash = liveKey.indexOf(QLatin1Char('/'));
                if (liveSlash > 0 && liveKey.left(liveSlash) == service) {
                    serviceStillUsed = true;
                    break;
                }
            }
            if (!serviceStillUsed)
                m_busWatcher->removeWatchedService(service);
        }
        return;
    }
    const QString service = m_entries.at(idx).service;
    const QString path = m_entries.at(idx).path;

    beginRemoveRows({}, idx, idx);
    {
        QMutexLocker lock(&m_imgMutex);
        m_entries.removeAt(idx);
    }
    endRemoveRows();

    // Запоздавший GetAll больше не должен воскресить элемент
    m_liveKeys.remove(key);
    disconnectItemSignals(service, path);

    bool serviceStillUsed = false;
    for (const QString &liveKey : std::as_const(m_liveKeys)) {
        const int slash = liveKey.indexOf(QLatin1Char('/'));
        if (slash > 0 && liveKey.left(slash) == service) {
            serviceStillUsed = true;
            break;
        }
    }
    if (!serviceStillUsed && m_busWatcher && !service.isEmpty())
        m_busWatcher->removeWatchedService(service);

    emit countChanged();
    if (m_adaptor)
        emit m_adaptor->StatusNotifierItemUnregistered(key);
}

void StatusNotifier::disconnectItemSignals(const QString &service, const QString &path)
{
    const QString key = service + path;
    if (!m_connectedKeys.contains(key)) return;
    m_connectedKeys.remove(key);
    QDBusConnection bus = QDBusConnection::sessionBus();
    for (const char *sig : { "NewIcon", "NewTitle", "NewStatus", "NewToolTip" }) {
        bus.disconnect(service, path, QLatin1String(kItemIface),
                       QLatin1String(sig), this, SLOT(onItemSignal()));
    }
}

int StatusNotifier::indexOfKey(const QString &key) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).key == key) return i;
    }
    return -1;
}

void StatusNotifier::callItemMethod(int index, const QString &method, int x, int y)
{
    if (index < 0 || index >= m_entries.size()) return;
    const Entry &e = m_entries.at(index);
    if (e.service.isEmpty() || e.path.isEmpty()) return;
    QDBusMessage msg = QDBusMessage::createMethodCall(e.service, e.path, QLatin1String(kItemIface), method);
    msg << x << y;
    QDBusConnection::sessionBus().asyncCall(msg, 3000);
}

void StatusNotifier::activate(int index, int x, int y)
{
    callItemMethod(index, QStringLiteral("Activate"), x, y);
}

void StatusNotifier::secondaryActivate(int index, int x, int y)
{
    callItemMethod(index, QStringLiteral("SecondaryActivate"), x, y);
}

void StatusNotifier::contextMenu(int index, int x, int y)
{
    callItemMethod(index, QStringLiteral("ContextMenu"), x, y);
}

void StatusNotifier::upsertSyntheticForTest(const QString &serviceKey,
                                            const QString &itemId,
                                            const QString &title,
                                            const QString &status,
                                            const QString &iconName,
                                            const QImage &pixmap)
{
    const int idx = indexOfKey(serviceKey);
    if (idx < 0) {
        Entry e;
        e.key = serviceKey;
        e.itemId = itemId;
        e.title = title;
        e.status = status;
        e.iconName = iconName;
        e.pixmap = pixmap;
        const int row = m_entries.size();
        beginInsertRows({}, row, row);
        {
            QMutexLocker lock(&m_imgMutex);
            m_entries.append(e);
        }
        endInsertRows();
        emit countChanged();
    } else {
        {
            QMutexLocker lock(&m_imgMutex);
            Entry &e = m_entries[idx];
            e.itemId = itemId;
            e.title = title;
            e.status = status;
            e.iconName = iconName;
            e.pixmap = pixmap;
            e.revision++;
        }
        const QModelIndex mi = index(idx, 0);
        emit dataChanged(mi, mi);
    }
}

void StatusNotifier::removeSyntheticForTest(const QString &serviceKey)
{
    removeByKey(serviceKey);
}

void StatusNotifier::clearForTest()
{
    if (m_entries.isEmpty()) return;
    beginResetModel();
    {
        QMutexLocker lock(&m_imgMutex);
        m_entries.clear();
    }
    endResetModel();
    emit countChanged();
}
