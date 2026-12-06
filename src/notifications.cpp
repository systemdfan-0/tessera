#include "notifications.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QTime>
#include <QWindow>

#ifdef TESSERA_HAS_LAYER_SHELL
#include <LayerShellQt/Window>
#endif

namespace {
constexpr auto kServiceName = "org.freedesktop.Notifications";
constexpr auto kObjectPath = "/org/freedesktop/Notifications";
}

NotificationsAdaptor::NotificationsAdaptor(Notifications *parent)
    : QDBusAbstractAdaptor(parent)
    , m_owner(parent)
{
}

uint NotificationsAdaptor::Notify(const QString &app_name,
                                  uint replaces_id,
                                  const QString &app_icon,
                                  const QString &summary,
                                  const QString &body,
                                  const QStringList &actions,
                                  const QVariantMap &hints,
                                  int expire_timeout)
{
    return m_owner->receiveNotification(app_name, replaces_id, app_icon, summary, body, actions, hints, expire_timeout);
}

void NotificationsAdaptor::CloseNotification(uint id)
{
    // reason = 3 (closed by CloseNotification call)
    m_owner->closeNotificationById(id, 3);
}

QStringList NotificationsAdaptor::GetCapabilities()
{
    return {
        QStringLiteral("body"),
        QStringLiteral("actions"),
        QStringLiteral("icon-static"),
        QStringLiteral("persistence")
    };
}

QString NotificationsAdaptor::GetServerInformation(QString &vendor, QString &version, QString &spec_version)
{
    vendor = QStringLiteral("Tessera");
    version = QStringLiteral(TESSERA_VERSION);
    spec_version = QStringLiteral("1.2");
    return QStringLiteral("Tessera");
}

Notifications::Notifications(QObject *parent)
    : QObject(parent)
{
}

bool Notifications::isTesseraSession(const QString &xdgCurrentDesktop)
{
    const QStringList parts = xdgCurrentDesktop.split(':', Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part.trimmed().compare(QLatin1String("tessera"), Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

QString Notifications::normalizeDesktopEntry(const QString &raw)
{
    QString s = raw.trimmed();
    if (s.isEmpty()) return {};
    if (s.contains('/')) s = QFileInfo(s).fileName();
    if (s.endsWith(QLatin1String(".desktop"), Qt::CaseInsensitive))
        s.chop(8);
    return s.toLower();
}

QString Notifications::resolveDesktopEntry(const QString &appName, const QVariantMap &hints)
{
    static const char *keys[] = { "desktop-entry", "desktop_entry", "x-kde-appname" };
    for (const char *k : keys) {
        const QString val = normalizeDesktopEntry(hints.value(QLatin1String(k)).toString());
        if (!val.isEmpty()) return val;
    }
    return normalizeDesktopEntry(appName);
}

QVariantList Notifications::parseActions(const QStringList &actions)
{
    QVariantList out;
    for (int i = 0; i + 1 < actions.size(); i += 2) {
        QVariantMap item;
        item.insert(QStringLiteral("key"), actions.at(i));
        item.insert(QStringLiteral("label"), actions.at(i + 1));
        out.append(item);
    }
    return out;
}

QString Notifications::stripMarkup(const QString &text)
{
    if (text.isEmpty()) return {};
    static const QRegularExpression tagRe(QStringLiteral("<[^>]*>"));
    QString s = text;
    s.replace(tagRe, QString());
    s.replace(QLatin1String("&amp;"), QLatin1String("&"));
    s.replace(QLatin1String("&lt;"), QLatin1String("<"));
    s.replace(QLatin1String("&gt;"), QLatin1String(">"));
    s.replace(QLatin1String("&quot;"), QLatin1String("\""));
    s.replace(QLatin1String("&#39;"), QLatin1String("'"));
    s.replace(QLatin1String("&apos;"), QLatin1String("'"));
    return s.trimmed();
}

int Notifications::resolveTimeoutMs(int expireTimeout, int defaultMs)
{
    if (expireTimeout < 0) return defaultMs;
    if (expireTimeout == 0) return 0;
    return qBound(1000, expireTimeout, 60000);
}

QString Notifications::relativeTimeText(qint64 timestampMs, qint64 nowMs)
{
    if (timestampMs <= 0) return {};
    if (nowMs <= 0) nowMs = QDateTime::currentMSecsSinceEpoch();

    qint64 diff = nowMs - timestampMs;
    if (diff < 0) diff = 0;
    if (diff < 60'000) return QStringLiteral("только что");
    if (diff < 3'600'000)
        return QStringLiteral("%1 мин назад").arg(diff / 60'000);

    const QDateTime then = QDateTime::fromMSecsSinceEpoch(timestampMs);
    const QDateTime now = QDateTime::fromMSecsSinceEpoch(nowMs);
    const QDate thenDate = then.date();
    const QDate nowDate = now.date();
    const QString time = then.toString(QStringLiteral("HH:mm"));

    if (thenDate == nowDate)
        return QStringLiteral("%1 ч назад").arg(diff / 3'600'000);
    if (thenDate == nowDate.addDays(-1))
        return QStringLiteral("вчера, %1").arg(time);
    if (thenDate.year() == nowDate.year())
        return QStringLiteral("%1, %2").arg(then.toString(QStringLiteral("dd.MM")), time);
    return QStringLiteral("%1, %2")
        .arg(then.toString(QStringLiteral("dd.MM.yyyy")), time);
}

QString Notifications::relativeTime(qint64 timestampMs) const
{
    return relativeTimeText(timestampMs, QDateTime::currentMSecsSinceEpoch());
}

bool Notifications::startService()
{
    if (m_active) return true;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return false;

    const bool inTessera = isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP"));
    QDBusConnectionInterface *iface = bus.interface();
    const bool alreadyOwned = iface && iface->isServiceRegistered(QLatin1String(kServiceName));

    // В чужом окружении (GNOME, KDE и т.п.) не перехватываем уже занятое имя
    if (alreadyOwned && !inTessera)
        return false;

    if (!m_adaptor)
        m_adaptor = new NotificationsAdaptor(this);

    if (!bus.registerObject(QLatin1String(kObjectPath), this))
        return false;

    if (inTessera) {
        if (!iface || iface->registerService(QLatin1String(kServiceName),
                                             QDBusConnectionInterface::ReplaceExistingService,
                                             QDBusConnectionInterface::DontAllowReplacement)
                         == QDBusConnectionInterface::ServiceNotRegistered) {
            bus.unregisterObject(QLatin1String(kObjectPath));
            return false;
        }
    } else if (!iface || iface->registerService(QLatin1String(kServiceName),
                                                QDBusConnectionInterface::DontQueueService,
                                                QDBusConnectionInterface::AllowReplacement)
                             == QDBusConnectionInterface::ServiceNotRegistered) {
        // Вне сеанса Tessera имя занимаем только пока оно свободно и отдаём настоящему демону
        bus.unregisterObject(QLatin1String(kObjectPath));
        return false;
    }

    m_active = true;
    emit activeChanged();
    return true;
}

uint Notifications::receiveNotification(const QString &appName,
                                        uint replacesId,
                                        const QString &appIcon,
                                        const QString &summary,
                                        const QString &body,
                                        const QStringList &actions,
                                        const QVariantMap &hints,
                                        int expireTimeout)
{
    Entry entry;
    entry.id = replacesId > 0 ? replacesId : m_nextId++;
    if (replacesId >= m_nextId) m_nextId = replacesId + 1;
    entry.appName = appName.trimmed();
    entry.desktopEntry = resolveDesktopEntry(entry.appName, hints);
    entry.appIcon = appIcon.trimmed();
    entry.summary = stripMarkup(summary);
    entry.body = stripMarkup(body);
    entry.actions = parseActions(actions);
    for (const QVariant &v : entry.actions) {
        if (v.toMap().value(QStringLiteral("key")).toString() == QLatin1String("default")) {
            entry.hasDefaultAction = true;
            break;
        }
    }
    entry.timeoutMs = resolveTimeoutMs(expireTimeout, DefaultToastMs);
    entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
    entry.read = false;

    const int existing = replacesId > 0 ? indexOfId(replacesId) : -1;
    if (existing >= 0) m_entries.removeAt(existing);
    m_entries.prepend(entry);
    while (m_entries.size() > MaxHistory)
        m_entries.removeLast();

    if (!m_dnd)
        m_currentToastId = entry.id;
    emit changed();
    if (!m_dnd)
        emit toastChanged();
    return entry.id;
}

void Notifications::setDnd(bool on)
{
    if (m_dnd == on) return;
    m_dnd = on;
    if (m_dnd && m_currentToastId != 0) {
        m_currentToastId = 0;
        emit toastChanged();
    }
    emit dndChanged();
}

void Notifications::closeNotificationById(uint id, uint reason)
{
    const int idx = indexOfId(id);
    if (idx < 0) return;

    m_entries.removeAt(idx);
    const bool wasToast = (m_currentToastId == id);
    if (wasToast) m_currentToastId = 0;

    if (m_adaptor) emit m_adaptor->NotificationClosed(id, reason);
    emit notificationClosed(id, reason);
    emit changed();
    if (wasToast) showNextToast();
}

int Notifications::unreadCount() const
{
    int count = 0;
    for (const Entry &e : m_entries) {
        if (!e.read) ++count;
    }
    return count;
}

QVariantList Notifications::items() const
{
    QVariantList out;
    out.reserve(m_entries.size());
    for (const Entry &e : m_entries)
        out.append(toVariantMap(e));
    return out;
}

QVariantMap Notifications::currentToast() const
{
    if (m_currentToastId == 0) return {};
    const int idx = indexOfId(m_currentToastId);
    return idx >= 0 ? toVariantMap(m_entries.at(idx)) : QVariantMap{};
}

int Notifications::unreadForApp(const QString &appId, const QString &appName) const
{
    const QString normId = normalizeDesktopEntry(appId);
    const QString normName = normalizeDesktopEntry(appName);
    if (normId.isEmpty() && normName.isEmpty()) return 0;

    int count = 0;
    for (const Entry &e : m_entries) {
        if (!e.read && matchesApp(e, normId, normName)) ++count;
    }
    return count;
}

void Notifications::markAllRead()
{
    bool any = false;
    for (Entry &e : m_entries) {
        if (!e.read) { e.read = true; any = true; }
    }
    if (any) emit changed();
}

void Notifications::markAppRead(const QString &appId, const QString &appName)
{
    const QString normId = normalizeDesktopEntry(appId);
    const QString normName = normalizeDesktopEntry(appName);
    if (normId.isEmpty() && normName.isEmpty()) return;

    bool any = false;
    for (Entry &e : m_entries) {
        if (!e.read && matchesApp(e, normId, normName)) { e.read = true; any = true; }
    }
    if (any) emit changed();
}

void Notifications::dismiss(uint id)
{
    // reason = 2 (dismissed by user)
    closeNotificationById(id, 2);
}

void Notifications::expireToast(uint id)
{
    if (m_currentToastId != id) return;
    m_currentToastId = 0;
    if (m_adaptor) emit m_adaptor->NotificationClosed(id, 1);
    emit notificationClosed(id, 1);
    emit toastChanged();
}

void Notifications::invokeAction(uint id, const QString &actionKey)
{
    int idx = indexOfId(id);
    if (idx < 0) return;

    const QString key = actionKey.isEmpty() ? QStringLiteral("default") : actionKey;
    bool hasKey = false;
    for (const QVariant &v : m_entries.at(idx).actions) {
        if (v.toMap().value(QStringLiteral("key")).toString() == key) {
            hasKey = true;
            break;
        }
    }

    if (hasKey) {
        if (m_adaptor) emit m_adaptor->ActionInvoked(id, key);
        emit actionInvoked(id, key);

        // Обработчик действия (например, Drives для «Игнорировать») мог
        // закрыть уведомление. Не обращаемся к устаревшему индексу.
        idx = indexOfId(id);
        if (idx < 0) return;
    }

    m_entries[idx].read = true;
    const bool wasToast = (m_currentToastId == id);
    if (wasToast) m_currentToastId = 0;

    emit changed();
    if (wasToast) emit toastChanged();
}

void Notifications::clearAll()
{
    if (m_entries.isEmpty() && m_currentToastId == 0) return;
    const QList<Entry> copy = m_entries;
    m_entries.clear();
    m_currentToastId = 0;
    for (const Entry &e : copy) {
        if (m_adaptor) emit m_adaptor->NotificationClosed(e.id, 2);
        emit notificationClosed(e.id, 2);
    }
    emit changed();
    emit toastChanged();
}

void Notifications::seedDemoNotifications()
{
    if (!m_entries.isEmpty()) return;

    struct Demo {
        QString appName;
        QString desktopEntry;
        QString appIcon;
        QString summary;
        QString body;
        QStringList actions;
        qint64 timestampMs;
    };

    const QDateTime now = QDateTime::currentDateTime();
    const qint64 nowMs = now.toMSecsSinceEpoch();
    const qint64 yesterday = QDateTime(now.date().addDays(-1), QTime(14, 20)).toMSecsSinceEpoch();
    const QList<Demo> demos = {
        { QStringLiteral("Telegram Desktop"), QStringLiteral("org.telegram.desktop"),
          QStringLiteral("telegram"), QStringLiteral("Алиса"),
          QStringLiteral("Привет! Скинь, пожалуйста, макет нового центра уведомлений."),
          { QStringLiteral("default"), QStringLiteral("Открыть"),
            QStringLiteral("reply"), QStringLiteral("Ответить") },
          nowMs - 20'000 },
        { QStringLiteral("Telegram Desktop"), QStringLiteral("org.telegram.desktop"),
          QStringLiteral("telegram"), QStringLiteral("Команда дизайна"),
          QStringLiteral("Новая версия плиток готова к просмотру."),
          { QStringLiteral("default"), QStringLiteral("Открыть") },
          nowMs - 6 * 60'000 },
        { QStringLiteral("Firefox"), QStringLiteral("firefox"),
          QStringLiteral("firefox"), QStringLiteral("Обновление загружено"),
          QStringLiteral("Tessera 0.1.1 готов к установке после перезапуска."),
          {},
          nowMs - 12 * 60'000 },
        { QStringLiteral("Firefox"), QStringLiteral("firefox"),
          QStringLiteral("firefox"), QStringLiteral("Загрузка завершена"),
          QStringLiteral("tessera-0.1.1.tar.gz сохранён в «Загрузки»."),
          {},
          nowMs - 60 * 60'000 },
        { QStringLiteral("Система"), QStringLiteral("system"),
          QStringLiteral("drive-removable-media"), QStringLiteral("Подключён диск USB"),
          QStringLiteral("Открыть содержимое или игнорировать устройство."),
          { QStringLiteral("open"), QStringLiteral("Открыть"),
            QStringLiteral("ignore"), QStringLiteral("Игнорировать") },
          yesterday },
    };

    for (const Demo &d : demos) {
        Entry e;
        e.id = m_nextId++;
        e.appName = d.appName;
        e.desktopEntry = d.desktopEntry;
        e.appIcon = d.appIcon;
        e.summary = d.summary;
        e.body = d.body;
        e.actions = parseActions(d.actions);
        for (const QVariant &v : e.actions) {
            if (v.toMap().value(QStringLiteral("key")).toString() == QLatin1String("default")) {
                e.hasDefaultAction = true;
                break;
            }
        }
        e.timeoutMs = DefaultToastMs;
        e.timestampMs = d.timestampMs;
        e.read = false;
        m_entries.append(e);
    }

    emit changed();
}

void Notifications::configureToastWindow(QObject *window)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w) return;

#ifdef TESSERA_HAS_LAYER_SHELL
    if (QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        if (auto *ls = LayerShellQt::Window::get(w)) {
            ls->setLayer(LayerShellQt::Window::LayerOverlay);
            ls->setAnchors(LayerShellQt::Window::Anchors(
                LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorRight));
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            ls->setExclusiveZone(-1);
            ls->setMargins(QMargins(0, 24, 24, 0));
            ls->setScope(QStringLiteral("notification"));
        }
    }
#else
    Q_UNUSED(w);
#endif
}

QVariantMap Notifications::toVariantMap(const Entry &e)
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), e.id);
    m.insert(QStringLiteral("appName"), e.appName);
    m.insert(QStringLiteral("desktopEntry"), e.desktopEntry);
    m.insert(QStringLiteral("appIcon"), e.appIcon);
    m.insert(QStringLiteral("summary"), e.summary);
    m.insert(QStringLiteral("body"), e.body);
    m.insert(QStringLiteral("actions"), e.actions);
    m.insert(QStringLiteral("hasDefaultAction"), e.hasDefaultAction);
    m.insert(QStringLiteral("timeoutMs"), e.timeoutMs);
    m.insert(QStringLiteral("timestampMs"), e.timestampMs);
    m.insert(QStringLiteral("read"), e.read);
    return m;
}

bool Notifications::matchesApp(const Entry &e, const QString &normId, const QString &normName)
{
    if (!normId.isEmpty()) {
        if (e.desktopEntry == normId) return true;
        if (!e.appName.isEmpty() && normalizeDesktopEntry(e.appName) == normId) return true;
    }
    if (!normName.isEmpty()) {
        if (e.desktopEntry == normName) return true;
        if (!e.appName.isEmpty() && normalizeDesktopEntry(e.appName) == normName) return true;
    }
    return false;
}

int Notifications::indexOfId(uint id) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).id == id) return i;
    }
    return -1;
}

void Notifications::showNextToast()
{
    if (m_dnd) {
        m_currentToastId = 0;
        emit toastChanged();
        return;
    }
    for (const Entry &e : m_entries) {
        if (!e.read) {
            m_currentToastId = e.id;
            emit toastChanged();
            return;
        }
    }
    emit toastChanged();
}
