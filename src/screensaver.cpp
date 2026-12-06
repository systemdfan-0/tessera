#include "screensaver.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QGuiApplication>
#include <QDebug>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <qguiapplication_platform.h>
#include <wayland-client.h>

#include "qwayland-idle-inhibit-unstable-v1.h"

namespace {

constexpr auto kServiceName = "org.freedesktop.ScreenSaver";
constexpr auto kObjectPath = "/org/freedesktop/ScreenSaver";

} // namespace

class IdleInhibitManager
    : public QWaylandClientExtensionTemplate<IdleInhibitManager>
    , public QtWayland::zwp_idle_inhibit_manager_v1
{
public:
    IdleInhibitManager()
        : QWaylandClientExtensionTemplate<IdleInhibitManager>(1)
    {
    }
};

class IdleInhibitor : public QObject, public QtWayland::zwp_idle_inhibitor_v1
{
public:
    IdleInhibitor(::zwp_idle_inhibitor_v1 *object, wl_surface *surface)
        : QtWayland::zwp_idle_inhibitor_v1(object)
        , m_surface(surface)
    {
    }

    ~IdleInhibitor() override
    {
        if (isInitialized()) destroy();
        if (m_surface) wl_surface_destroy(m_surface);
    }

private:
    wl_surface *m_surface = nullptr;
};

ScreenSaverAdaptor::ScreenSaverAdaptor(ScreenSaver *parent)
    : QDBusAbstractAdaptor(parent)
    , m_owner(parent)
{
}

uint ScreenSaverAdaptor::Inhibit(const QString &applicationName, const QString &reason)
{
    return m_owner->addInhibitor(applicationName, reason);
}

void ScreenSaverAdaptor::UnInhibit(uint cookie)
{
    m_owner->removeInhibitor(cookie);
}

bool ScreenSaverAdaptor::GetActive()
{
    return m_owner->inhibited();
}

void ScreenSaverAdaptor::SimulateUserActivity()
{
    // Активность пользователя и так приходит в композитор через wl_seat.
}

void ScreenSaverAdaptor::LockScreen()
{
    // Блокировкой управляет swayidle/swaylock, а не этот сервис.
}

ScreenSaver::ScreenSaver(QObject *parent)
    : QObject(parent)
{
    if (qGuiApp
        && QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        m_manager = new IdleInhibitManager;
        m_manager->setParent(this);
    }
}

ScreenSaver::~ScreenSaver()
{
    qDeleteAll(m_inhibitors);
    m_inhibitors.clear();
}

bool ScreenSaver::startService()
{
    if (m_started) return true;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return false;

    if (!m_adaptor)
        m_adaptor = new ScreenSaverAdaptor(this);

    if (!bus.registerObject(QLatin1String(kObjectPath), this))
        return false;

    QDBusConnectionInterface *iface = bus.interface();
    if (!iface
        || iface->registerService(QLatin1String(kServiceName),
                                  QDBusConnectionInterface::DontQueueService,
                                  QDBusConnectionInterface::AllowReplacement)
               == QDBusConnectionInterface::ServiceNotRegistered) {
        bus.unregisterObject(QLatin1String(kObjectPath));
        return false;
    }

    m_started = true;
    return true;
}

uint ScreenSaver::addInhibitor(const QString &applicationName, const QString &reason)
{
    QObject *inhibitor = createInhibitor();
    if (!inhibitor) {
        qWarning() << "tessera: idle inhibitor unavailable for" << applicationName
                   << reason;
        return 0;
    }

    const uint cookie = m_nextCookie++;
    if (m_nextCookie == 0) m_nextCookie = 1; // 0 зарезервирован как ошибка
    m_inhibitors.insert(cookie, inhibitor);
    updateInhibited();
    return cookie;
}

void ScreenSaver::removeInhibitor(uint cookie)
{
    QObject *inhibitor = m_inhibitors.take(cookie);
    if (!inhibitor) return;
    delete inhibitor;
    updateInhibited();
}

QObject *ScreenSaver::createInhibitor()
{
    if (!m_manager || !m_manager->isActive()) return nullptr;

    auto *native = qGuiApp
        ? qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()
        : nullptr;
    if (!native || !native->compositor()) return nullptr;

    wl_surface *surface = wl_compositor_create_surface(native->compositor());
    if (!surface) return nullptr;

    auto *inhibitor = m_manager->create_inhibitor(surface);
    if (!inhibitor) {
        wl_surface_destroy(surface);
        return nullptr;
    }
    return new IdleInhibitor(inhibitor, surface);
}

void ScreenSaver::updateInhibited()
{
    const bool inhibited = !m_inhibitors.isEmpty();
    if (inhibited == m_inhibited) return;
    m_inhibited = inhibited;
    if (m_adaptor) emit m_adaptor->ActiveChanged(inhibited);
    emit inhibitedChanged();
}
