#include "toplevels.h"
#include "appmodel.h"

#include <QGuiApplication>
#include <QMargins>
#include <QScreen>
#include <QWindow>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <cstring>
#include <qguiapplication_platform.h>

#include "qwayland-wlr-foreign-toplevel-management-unstable-v1.h"

#ifdef TESSERA_HAS_LAYER_SHELL
#include <LayerShellQt/Window>
#endif

namespace {

wl_seat *currentWaylandSeat()
{
    if (!qGuiApp) return nullptr;
    if (auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        if (wl_seat *s = wl->seat()) return s;
        return wl->lastInputSeat();
    }
    return nullptr;
}

} // namespace

class ToplevelHandle : public QtWayland::zwlr_foreign_toplevel_handle_v1
{
public:
    ToplevelHandle(Toplevels *owner, quint64 id, struct ::zwlr_foreign_toplevel_handle_v1 *obj)
        : QtWayland::zwlr_foreign_toplevel_handle_v1(obj)
        , m_owner(owner)
        , m_id(id)
    {
    }

    ~ToplevelHandle() override
    {
        if (isInitialized()) destroy();
    }

    quint64 id() const { return m_id; }
    QString pendingTitle;
    QString pendingAppId;
    Toplevels::StateFlags pendingFlags;

protected:
    void zwlr_foreign_toplevel_handle_v1_title(const QString &title) override
    {
        pendingTitle = title;
    }

    void zwlr_foreign_toplevel_handle_v1_app_id(const QString &app_id) override
    {
        pendingAppId = app_id;
    }

    void zwlr_foreign_toplevel_handle_v1_state(wl_array *state) override
    {
        if (!state || !state->data || state->size == 0) {
            pendingFlags = {};
            return;
        }
        const QByteArray raw(static_cast<const char *>(state->data), static_cast<int>(state->size));
        pendingFlags = Toplevels::decodeStates(raw);
    }

    void zwlr_foreign_toplevel_handle_v1_done() override
    {
        if (m_owner) m_owner->commitHandle(this);
    }

    void zwlr_foreign_toplevel_handle_v1_closed() override
    {
        if (m_owner) m_owner->removeHandle(this);
        delete this;
    }

private:
    Toplevels *m_owner;
    quint64 m_id;
};

class ToplevelManager
    : public QWaylandClientExtensionTemplate<ToplevelManager>
    , public QtWayland::zwlr_foreign_toplevel_manager_v1
{
public:
    explicit ToplevelManager(Toplevels *owner)
        : QWaylandClientExtensionTemplate<ToplevelManager>(3)
        , m_owner(owner)
    {
        connect(this, &QWaylandClientExtension::activeChanged, this, [this] {
            if (m_owner) m_owner->setAvailable(isActive());
        });
    }

    ~ToplevelManager() override
    {
        if (isInitialized()) stop();
    }

protected:
    void zwlr_foreign_toplevel_manager_v1_toplevel(struct ::zwlr_foreign_toplevel_handle_v1 *toplevel) override
    {
        if (!m_owner || !toplevel) return;
        new ToplevelHandle(m_owner, m_owner->m_nextId++, toplevel);
    }

    void zwlr_foreign_toplevel_manager_v1_finished() override
    {
        if (m_owner) m_owner->setAvailable(false);
    }

private:
    Toplevels *m_owner;
};

Toplevels::Toplevels(QObject *parent)
    : QAbstractListModel(parent)
{
    if (qGuiApp && QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        m_manager = new ToplevelManager(this);
        m_available = m_manager->isActive();
    }
}

Toplevels::~Toplevels()
{
    for (const Entry &e : m_entries) {
        delete e.handle;
    }
    m_entries.clear();
    delete m_manager;
    m_manager = nullptr;
}

int Toplevels::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant Toplevels::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) return {};
    const Entry &e = m_entries.at(index.row());
    switch (role) {
    case IdRole: return QVariant::fromValue<qulonglong>(e.id);
    case TitleRole: return e.title.isEmpty() ? e.appId : e.title;
    case AppIdRole: return e.appId;
    case IconNameRole: return e.iconName;
    case ActiveRole: return e.flags.active;
    case MinimizedRole: return e.flags.minimized;
    case MaximizedRole: return e.flags.maximized;
    case FullscreenRole: return e.flags.fullscreen;
    default: return {};
    }
}

QHash<int, QByteArray> Toplevels::roleNames() const
{
    return {
        { IdRole, "windowId" },
        { TitleRole, "title" },
        { AppIdRole, "appId" },
        { IconNameRole, "iconName" },
        { ActiveRole, "active" },
        { MinimizedRole, "minimized" },
        { MaximizedRole, "maximized" },
        { FullscreenRole, "fullscreen" }
    };
}

bool Toplevels::hasLayerShell() const
{
#ifdef TESSERA_HAS_LAYER_SHELL
    return true;
#else
    return false;
#endif
}

bool Toplevels::inTesseraSession() const
{
    return isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP"));
}

bool Toplevels::isTesseraSession(const QString &xdgCurrentDesktop)
{
    const QStringList parts = xdgCurrentDesktop.split(':', Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part.trimmed().compare(QLatin1String("tessera"), Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

bool Toplevels::isOwnWindow(const QString &appId)
{
    const QString id = appId.trimmed().toLower();
    return id == QLatin1String("io.github.systemdfan.tessera")
        || id == QLatin1String("tessera-shell")
        || id == QLatin1String("tessera");
}

QString Toplevels::resolveIconName(const QString &appId)
{
    const QString clean = appId.trimmed();
    if (clean.isEmpty()) return QStringLiteral("application-x-executable");
    if (const AppEntry *e = AppModel::instance()->entry(clean)) {
        if (!e->icon.isEmpty()) return e->icon;
    }
    if (clean.endsWith(QLatin1String(".desktop"), Qt::CaseInsensitive)) {
        const QString stripped = clean.chopped(8);
        if (const AppEntry *e = AppModel::instance()->entry(stripped)) {
            if (!e->icon.isEmpty()) return e->icon;
        }
    }
    return clean.toLower();
}

Toplevels::StateFlags Toplevels::decodeStates(const QByteArray &raw)
{
    StateFlags out;
    const int n = raw.size() / static_cast<int>(sizeof(quint32));
    for (int i = 0; i < n; ++i) {
        quint32 val = 0;
        std::memcpy(&val, raw.constData() + i * sizeof(quint32), sizeof(quint32));
        switch (val) {
        case QtWayland::zwlr_foreign_toplevel_handle_v1::state_maximized: out.maximized = true; break;
        case QtWayland::zwlr_foreign_toplevel_handle_v1::state_minimized: out.minimized = true; break;
        case QtWayland::zwlr_foreign_toplevel_handle_v1::state_activated: out.active = true; break;
        case QtWayland::zwlr_foreign_toplevel_handle_v1::state_fullscreen: out.fullscreen = true; break;
        default: break;
        }
    }
    return out;
}

void Toplevels::activate(int index)
{
    if (index < 0 || index >= m_entries.size()) return;
    ToplevelHandle *h = m_entries.at(index).handle;
    if (!h) return;
    if (m_entries.at(index).flags.minimized) h->unset_minimized();
    if (wl_seat *seat = currentWaylandSeat()) h->activate(seat);
}

void Toplevels::toggleMinimize(int index)
{
    if (index < 0 || index >= m_entries.size()) return;
    const Entry &e = m_entries.at(index);
    if (!e.handle) return;
    if (e.flags.active && !e.flags.minimized) {
        e.handle->set_minimized();
    } else {
        if (e.flags.minimized) e.handle->unset_minimized();
        if (wl_seat *seat = currentWaylandSeat()) e.handle->activate(seat);
    }
}

void Toplevels::toggleMaximize(int index)
{
    if (index < 0 || index >= m_entries.size()) return;
    const Entry &e = m_entries.at(index);
    if (!e.handle) return;
    if (e.flags.maximized) e.handle->unset_maximized();
    else e.handle->set_maximized();
}

void Toplevels::close(int index)
{
    if (index < 0 || index >= m_entries.size()) return;
    if (ToplevelHandle *h = m_entries.at(index).handle) h->close();
}

void Toplevels::configureTaskbarWindow(QObject *window, int height)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w) return;

#ifdef TESSERA_HAS_LAYER_SHELL
    if (QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        if (auto *ls = LayerShellQt::Window::get(w)) {
            ls->setLayer(LayerShellQt::Window::LayerTop);
            ls->setAnchors(LayerShellQt::Window::Anchors(
                LayerShellQt::Window::AnchorBottom | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
            ls->setExclusiveZone(height);
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            ls->setMargins(QMargins(0, 0, 0, 0));
            ls->setScope(QStringLiteral("tessera-taskbar"));
        }
    }
#else
    Q_UNUSED(w);
    Q_UNUSED(height);
#endif
}

void Toplevels::configureWallpaperWindow(QObject *window, QObject *screen)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w) return;

    auto *s = qobject_cast<QScreen *>(screen);
    if (!s && screen) {
        const QString name = screen->property("name").toString();
        if (!name.isEmpty()) {
            for (QScreen *cand : QGuiApplication::screens()) {
                if (cand->name() == name) { s = cand; break; }
            }
        }
    }
    if (!s) s = w->screen();
    if (s) w->setScreen(s);

#ifdef TESSERA_HAS_LAYER_SHELL
    if (QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        if (auto *ls = LayerShellQt::Window::get(w)) {
            if (s) ls->setScreen(s);
            ls->setLayer(LayerShellQt::Window::LayerBackground);
            ls->setAnchors(LayerShellQt::Window::Anchors(
                LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
                | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
            ls->setExclusiveZone(-1);
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            ls->setMargins(QMargins(0, 0, 0, 0));
            ls->setScope(QStringLiteral("tessera-wallpaper"));
        }
    }
#else
    Q_UNUSED(w);
#endif
}

void Toplevels::configurePopoverWindow(QObject *window, int rightMargin, int bottomMargin)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w) return;

#ifdef TESSERA_HAS_LAYER_SHELL
    if (QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        if (auto *ls = LayerShellQt::Window::get(w)) {
            ls->setLayer(LayerShellQt::Window::LayerOverlay);
            ls->setAnchors(LayerShellQt::Window::Anchors(
                LayerShellQt::Window::AnchorBottom | LayerShellQt::Window::AnchorRight));
            ls->setExclusiveZone(0);
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
            ls->setMargins(QMargins(0, 0, rightMargin, bottomMargin));
            ls->setScope(QStringLiteral("tessera-popover"));
        }
    }
#else
    Q_UNUSED(w);
    Q_UNUSED(rightMargin);
    Q_UNUSED(bottomMargin);
#endif
}

void Toplevels::configureNotificationCenterWindow(QObject *window, int bottomMargin)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w) return;

#ifdef TESSERA_HAS_LAYER_SHELL
    if (QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        if (auto *ls = LayerShellQt::Window::get(w)) {
            // Правая боковая панель на всю высоту над панелью задач: верхний и
            // нижний якоря растягивают окно, ширина задаётся из QML.
            ls->setLayer(LayerShellQt::Window::LayerOverlay);
            ls->setAnchors(LayerShellQt::Window::Anchors(
                LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
                | LayerShellQt::Window::AnchorRight));
            ls->setExclusiveZone(0);
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
            ls->setMargins(QMargins(0, 0, 0, qMax(0, bottomMargin)));
            ls->setScope(QStringLiteral("tessera-notifications"));
        }
    }
#else
    Q_UNUSED(w);
    Q_UNUSED(bottomMargin);
#endif
}

void Toplevels::configureOsdWindow(QObject *window, int leftMargin, int bottomMargin)
{
    auto *w = qobject_cast<QWindow *>(window);
    if (!w) return;

#ifdef TESSERA_HAS_LAYER_SHELL
    if (QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        if (auto *ls = LayerShellQt::Window::get(w)) {
            // OSD поверх всего, по центру снизу: заголовок «Пуска» живёт слева
            // сверху, и индикатор не перекрывает его. Без клавиатурного фокуса
            // и без места в панели задач.
            ls->setLayer(LayerShellQt::Window::LayerOverlay);
            ls->setAnchors(LayerShellQt::Window::Anchors(
                LayerShellQt::Window::AnchorBottom | LayerShellQt::Window::AnchorLeft));
            ls->setExclusiveZone(-1);
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            ls->setMargins(QMargins(qMax(0, leftMargin), 0, 0, qMax(0, bottomMargin)));
            ls->setScope(QStringLiteral("tessera-osd"));
        }
    }
#else
    Q_UNUSED(w);
    Q_UNUSED(leftMargin);
    Q_UNUSED(bottomMargin);
#endif
}

int Toplevels::indexOfId(quint64 id) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).id == id) return i;
    }
    return -1;
}

void Toplevels::commitHandle(ToplevelHandle *handle)
{
    if (!handle) return;
    if (isOwnWindow(handle->pendingAppId)) {
        removeHandle(handle);
        return;
    }

    const int idx = indexOfId(handle->id());
    if (idx < 0) {
        Entry e;
        e.id = handle->id();
        e.title = handle->pendingTitle;
        e.appId = handle->pendingAppId;
        e.iconName = resolveIconName(e.appId);
        e.flags = handle->pendingFlags;
        e.handle = handle;
        const int row = m_entries.size();
        beginInsertRows({}, row, row);
        m_entries.append(e);
        endInsertRows();
        emit countChanged();
        emit toplevelAdded(e.appId, e.title);
    } else {
        Entry &e = m_entries[idx];
        e.title = handle->pendingTitle;
        if (e.appId != handle->pendingAppId) {
            e.appId = handle->pendingAppId;
            e.iconName = resolveIconName(e.appId);
        }
        e.flags = handle->pendingFlags;
        const QModelIndex mi = index(idx, 0);
        emit dataChanged(mi, mi);
    }
}

void Toplevels::removeHandle(ToplevelHandle *handle)
{
    if (!handle) return;
    const int idx = indexOfId(handle->id());
    if (idx < 0) return;
    beginRemoveRows({}, idx, idx);
    m_entries.removeAt(idx);
    endRemoveRows();
    emit countChanged();
}

void Toplevels::setAvailable(bool avail)
{
    if (m_available == avail) return;
    m_available = avail;
    emit availableChanged();
}

void Toplevels::upsertSyntheticForTest(quint64 windowId, const QString &title, const QString &appId, StateFlags flags)
{
    if (isOwnWindow(appId)) {
        removeSyntheticForTest(windowId);
        return;
    }
    const int idx = indexOfId(windowId);
    if (idx < 0) {
        Entry e;
        e.id = windowId;
        e.title = title;
        e.appId = appId;
        e.iconName = resolveIconName(appId);
        e.flags = flags;
        const int row = m_entries.size();
        beginInsertRows({}, row, row);
        m_entries.append(e);
        endInsertRows();
        emit countChanged();
        emit toplevelAdded(e.appId, e.title);
    } else {
        Entry &e = m_entries[idx];
        e.title = title;
        e.appId = appId;
        e.iconName = resolveIconName(appId);
        e.flags = flags;
        const QModelIndex mi = index(idx, 0);
        emit dataChanged(mi, mi);
    }
}

void Toplevels::removeSyntheticForTest(quint64 windowId)
{
    const int idx = indexOfId(windowId);
    if (idx < 0) return;
    beginRemoveRows({}, idx, idx);
    m_entries.removeAt(idx);
    endRemoveRows();
    emit countChanged();
}

void Toplevels::clearForTest()
{
    if (m_entries.isEmpty()) return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
}
