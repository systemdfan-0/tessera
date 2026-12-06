#include "inputsettings.h"
#include "inifile.h"
#include "keyboardlayouts.h"
#include "labwcconfig.h"
#include "toplevels.h"
#include "wayfireconfig.h"
#include "wayfireipc.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QTemporaryFile>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <algorithm>
#include <utility>
#include <qguiapplication_platform.h>
#include <csignal>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <wayland-client.h>

#include "qwayland-virtual-keyboard-unstable-v1.h"


namespace {



// PID композитора — владельца нашего Wayland-сокета (SO_PEERCRED).
pid_t waylandCompositorPid()
{
    if (!qGuiApp) return -1;
    auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wl || !wl->display()) return -1;
    const int fd = wl_display_get_fd(wl->display());
    if (fd < 0) return -1;
    struct ucred cred {};
    socklen_t len = sizeof(cred);
    if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &len) != 0)
        return -1;
    return cred.pid;
}

bool processCommIs(pid_t pid, const char *name)
{
    if (pid <= 1) return false;
    QFile f(QStringLiteral("/proc/%1/comm").arg(static_cast<qlonglong>(pid)));
    if (!f.open(QIODevice::ReadOnly)) return false;
    return f.readAll().trimmed() == QByteArray(name);
}

void terminateSessionFallback()
{
    const QString sid = qEnvironmentVariable("XDG_SESSION_ID");
    if (!sid.isEmpty())
        QProcess::startDetached(QStringLiteral("loginctl"),
                                { QStringLiteral("terminate-session"), sid });
}



void onWlKeymap(void *data, wl_keyboard *, uint32_t format, int32_t fd, uint32_t size)
{
    if (auto *self = static_cast<InputSettings *>(data))
        self->onWaylandKeymap(format, fd, size);
    else if (fd >= 0)
        ::close(fd);
}

void onWlEnter(void *, wl_keyboard *, uint32_t, wl_surface *, wl_array *) {}
void onWlLeave(void *, wl_keyboard *, uint32_t, wl_surface *) {}
void onWlKey(void *, wl_keyboard *, uint32_t, uint32_t, uint32_t, uint32_t) {}

void onWlModifiers(void *data, wl_keyboard *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t group)
{
    if (auto *self = static_cast<InputSettings *>(data))
        self->onWaylandModifiers(group);
}

void onWlRepeatInfo(void *, wl_keyboard *, int32_t, int32_t) {}

const wl_keyboard_listener kKeyboardListener = {
    onWlKeymap,
    onWlEnter,
    onWlLeave,
    onWlKey,
    onWlModifiers,
    onWlRepeatInfo
};

} // namespace

class VirtualKeyboardDevice : public QtWayland::zwp_virtual_keyboard_v1
{
public:
    explicit VirtualKeyboardDevice(struct ::zwp_virtual_keyboard_v1 *obj)
        : QtWayland::zwp_virtual_keyboard_v1(obj)
    {
    }
    ~VirtualKeyboardDevice() override
    {
        if (isInitialized()) destroy();
    }
};

class VirtualKeyboardManager
    : public QWaylandClientExtensionTemplate<VirtualKeyboardManager>
    , public QtWayland::zwp_virtual_keyboard_manager_v1
{
public:
    VirtualKeyboardManager()
        : QWaylandClientExtensionTemplate<VirtualKeyboardManager>(1)
    {
    }
};

InputSettings::InputSettings(QObject *parent)
    : QObject(parent)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(200);
    connect(&m_saveTimer, &QTimer::timeout, this, &InputSettings::applyAndSave);

    m_availableCursorThemes = LabwcConfig::discoverCursorThemes();
    reload();
    ensureWayfireIpc();
    if (qGuiApp && QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        m_vkbManager = new VirtualKeyboardManager;
        ensureWaylandKeyboard();
        connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow *) {
            ensureWaylandKeyboard();
            // При смене фокуса Wayland больше не присылает нам modifiers,
            // поэтому перечитываем состояние раскладки у композитора.
            if (m_wayfireIpc) m_wayfireIpc->requestKeyboardState();
        });
    }
}

InputSettings::~InputSettings()
{
    delete m_wayfireIpc;
    m_wayfireIpc = nullptr;
    delete m_vkbDevice;
    m_vkbDevice = nullptr;
    delete m_vkbManager;
    m_vkbManager = nullptr;
    if (m_wlKeyboard) {
        wl_keyboard_destroy(m_wlKeyboard);
        m_wlKeyboard = nullptr;
    }
}


QString InputSettings::userCompositorFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/tessera/compositor");
}

QString InputSettings::detectActiveCompositor(const QString &tesseraCompEnv,
                                              const QString &wayfireCfgEnv,
                                              const QString &wayfireSocketEnv,
                                              const QString &labwcPidEnv)
{
    const QString c = tesseraCompEnv.trimmed().toLower();
    if (c == QLatin1String("wayfire") || c == QLatin1String("labwc"))
        return c;
    if (!wayfireCfgEnv.trimmed().isEmpty() || !wayfireSocketEnv.trimmed().isEmpty())
        return QStringLiteral("wayfire");
    if (!labwcPidEnv.trimmed().isEmpty())
        return QStringLiteral("labwc");
    return QStringLiteral("labwc");
}

QString InputSettings::activeCompositor() const
{
    return detectActiveCompositor(qEnvironmentVariable("TESSERA_COMPOSITOR"),
                                  qEnvironmentVariable("WAYFIRE_CONFIG_FILE"),
                                  qEnvironmentVariable("WAYFIRE_SOCKET"),
                                  qEnvironmentVariable("LABWC_PID"));
}

QString InputSettings::currentLayoutCode() const
{
    // Имя из IPC-состояния Wayfire — самый точный источник (например, "ru").
    if (!m_currentLayoutName.isEmpty())
        return KeyboardLayouts::layoutShortLabel(m_currentLayoutName);
    if (m_layouts.isEmpty()) return QStringLiteral("EN");
    const int idx = qBound(0, m_currentLayoutIndex, m_layouts.size() - 1);
    return KeyboardLayouts::layoutShortLabel(m_layouts.at(idx));
}




void InputSettings::reload()
{
    const QString compText = IniFile::readText(userCompositorFile()).trimmed().toLower();
    if (compText.startsWith(QLatin1String("labwc")))
        m_preferredCompositor = QStringLiteral("labwc");
    else
        m_preferredCompositor = QStringLiteral("wayfire");

    const QString ud = WayfireConfig::userConfigDir();
    const QString sd = WayfireConfig::systemConfigDir();

    if (activeCompositor() == QLatin1String("wayfire")) {
        const QString uWf = WayfireConfig::userIniPath();
        const QString sWf = WayfireConfig::systemIniPath();
        QString iniText;
        bool validUtf8 = true;
        const bool userRead = IniFile::readTextChecked(uWf, &iniText, &validUtf8);
        if (!userRead || !validUtf8 || !WayfireConfig::iniUsable(iniText)) {
            // Пользовательский файл пуст, обрезан или без [autostart] —
            // сеанс всё равно запустится с системного шаблона.
            QString systemText;
            bool systemUtf8 = true;
            if (IniFile::readTextChecked(sWf, &systemText, &systemUtf8) && systemUtf8)
                iniText = systemText;
            else
                iniText.clear();
        }
        if (!iniText.trimmed().isEmpty()) {
            const WayfireConfig::Config wf = WayfireConfig::parseIniText(iniText);
            m_layouts = wf.env.layouts;
            m_toggleShortcut = wf.env.toggleShortcut;
            m_repeatDelay = wf.rc.repeatDelay;
            m_repeatRate = wf.rc.repeatRate;
            m_mousePointerSpeed = wf.mousePointerSpeed;
            m_touchpadPointerSpeed = wf.touchpadPointerSpeed;
            m_mouseNaturalScroll = wf.mouseNaturalScroll;
            m_touchpadNaturalScroll = wf.touchpadNaturalScroll;
            if (m_pointerDevice == QLatin1String("mouse") && wf.hasMousePointerSpeed) {
                m_pointerDevice = QStringLiteral("mouse");
            } else if (wf.hasTouchpadPointerSpeed) {
                m_pointerDevice = QStringLiteral("touchpad");
            } else if (wf.hasMousePointerSpeed) {
                m_pointerDevice = QStringLiteral("mouse");
            }
            m_pointerSpeed = m_pointerDevice == QLatin1String("mouse")
                ? m_mousePointerSpeed : m_touchpadPointerSpeed;
            m_naturalScroll = m_pointerDevice == QLatin1String("mouse")
                ? m_mouseNaturalScroll : m_touchpadNaturalScroll;
            m_tapToClick = wf.rc.tapToClick;
            m_windowDecorations = wf.rc.windowDecorations;
            m_cursorTheme = wf.env.cursorTheme;
            m_cursorSize = wf.env.cursorSize;
            m_windowAnimations = wf.windowAnimations;
            if (m_currentLayoutIndex >= m_layouts.size()) m_currentLayoutIndex = 0;

            emit changed();
            emit layoutChanged();
            return;
        }
    }

    if (Toplevels::isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP"))
        || qEnvironmentVariableIsSet("TESSERA_MIGRATE_LABWC")) {
        LabwcConfig::migrateUserRcXml(ud, sd);
    }

    const QString userEnv = ud + QStringLiteral("/environment");
    const QString sysEnv = sd + QStringLiteral("/environment");
    const QString envText = QFileInfo::exists(userEnv) ? IniFile::readText(userEnv) : IniFile::readText(sysEnv);
    const LabwcConfig::EnvConfig ec = LabwcConfig::parseEnvironmentText(envText);

    const QString userRc = ud + QStringLiteral("/rc.xml");
    const QString sysRc = sd + QStringLiteral("/rc.xml");
    const QString rcText = QFileInfo::exists(userRc) ? IniFile::readText(userRc) : IniFile::readText(sysRc);
    const LabwcConfig::RcConfig rc = LabwcConfig::parseRcXmlText(rcText);

    m_layouts = ec.layouts;
    m_toggleShortcut = ec.toggleShortcut;
    m_repeatDelay = rc.repeatDelay;
    m_repeatRate = rc.repeatRate;
    m_pointerSpeed = rc.pointerSpeed;
    m_naturalScroll = rc.naturalScroll;
    m_tapToClick = rc.tapToClick;
    m_windowDecorations = rc.windowDecorations;
    m_cursorTheme = ec.cursorTheme;
    m_cursorSize = ec.cursorSize;
    if (m_currentLayoutIndex >= m_layouts.size()) m_currentLayoutIndex = 0;

    emit changed();
    emit layoutChanged();
}

void InputSettings::toggleLayout(const QString &code)
{
    const QString c = code.trimmed().toLower();
    if (c.isEmpty()) return;
    QStringList next = m_layouts;
    if (next.contains(c)) {
        if (next.size() <= 1) return; // всегда оставляем хотя бы одну раскладку
        next.removeAll(c);
    } else {
        next.append(c);
    }
    setLayouts(next);
}

void InputSettings::setLayouts(const QStringList &layouts)
{
    QStringList clean;
    for (const QString &l : layouts) {
        const QString c = l.trimmed().toLower();
        if (!c.isEmpty() && !clean.contains(c)) clean.append(c);
    }
    if (clean.isEmpty() || clean == m_layouts) return;
    m_layouts = clean;
    // Состав раскладок изменился — имя из прошлого IPC-состояния больше не
    // гарантированно актуально, пока композитор не пришлёт новое.
    m_currentLayoutName.clear();
    if (m_currentLayoutIndex >= m_layouts.size()) {
        m_currentLayoutIndex = 0;
        emit layoutChanged();
    }
    emit changed();
    scheduleSave();
}

void InputSettings::setToggleShortcut(const QString &shortcutId)
{
    const QString s = shortcutId.trimmed();
    if (s.isEmpty() || s == m_toggleShortcut) return;
    m_toggleShortcut = s;
    emit changed();
    scheduleSave();
}

void InputSettings::setRepeatDelay(int ms)
{
    const int v = qBound(150, ms, 1000);
    if (v == m_repeatDelay) return;
    m_repeatDelay = v;
    emit changed();
    scheduleSave();
}

void InputSettings::setRepeatRate(int cps)
{
    const int v = qBound(10, cps, 80);
    if (v == m_repeatRate) return;
    m_repeatRate = v;
    emit changed();
    scheduleSave();
}

void InputSettings::setPointerSpeed(double speed)
{
    const double v = qRound(qBound(-1.0, speed, 1.0) * 20.0) / 20.0;
    if (qFuzzyCompare(v + 2.0, m_pointerSpeed + 2.0)) return;
    m_pointerSpeed = v;
    if (m_pointerDevice == QLatin1String("mouse")) m_mousePointerSpeed = v;
    else m_touchpadPointerSpeed = v;
    emit changed();
    scheduleSave();
}

void InputSettings::setNaturalScroll(bool on)
{
    if (on == m_naturalScroll) return;
    m_naturalScroll = on;
    if (m_pointerDevice == QLatin1String("mouse")) m_mouseNaturalScroll = on;
    else m_touchpadNaturalScroll = on;
    emit changed();
    scheduleSave();
}

void InputSettings::setPointerDevice(const QString &device)
{
    const QString clean = device.trimmed().toLower() == QLatin1String("mouse")
        ? QStringLiteral("mouse") : QStringLiteral("touchpad");
    if (clean == m_pointerDevice) return;
    m_pointerDevice = clean;
    m_pointerSpeed = clean == QLatin1String("mouse") ? m_mousePointerSpeed : m_touchpadPointerSpeed;
    m_naturalScroll = clean == QLatin1String("mouse") ? m_mouseNaturalScroll : m_touchpadNaturalScroll;
    emit changed();
}

void InputSettings::setTapToClick(bool on)
{
    if (on == m_tapToClick) return;
    m_tapToClick = on;
    emit changed();
    scheduleSave();
}

void InputSettings::setWindowDecorations(bool on)
{
    if (on == m_windowDecorations) return;
    m_windowDecorations = on;
    emit changed();
    scheduleSave();
}

void InputSettings::setCursorTheme(const QString &theme)
{
    const QString t = theme.trimmed();
    if (t.isEmpty() || t == m_cursorTheme) return;
    m_cursorTheme = t;
    emit changed();
    scheduleSave();
}

void InputSettings::setCursorSize(int size)
{
    const int s = qBound(16, size, 64);
    if (s == m_cursorSize) return;
    m_cursorSize = s;
    emit changed();
    scheduleSave();
}

void InputSettings::setPreferredCompositor(const QString &comp)
{
    const QString clean = comp.trimmed().toLower() == QLatin1String("labwc")
        ? QStringLiteral("labwc")
        : QStringLiteral("wayfire");
    if (clean == m_preferredCompositor) return;
    m_preferredCompositor = clean;
    emit changed();
    if (!IniFile::writeAtomic(userCompositorFile(), clean + QLatin1Char('\n')))
        qWarning() << "tessera: cannot save compositor preference:" << userCompositorFile();
}

void InputSettings::setWindowAnimations(const QString &mode)
{
    const QString lower = mode.trimmed().toLower();
    const QString clean = (lower == QLatin1String("off") || lower == QLatin1String("simple"))
        ? lower
        : QStringLiteral("normal");
    if (clean == m_windowAnimations) return;
    m_windowAnimations = clean;
    emit changed();
    scheduleSave();
}

void InputSettings::syncWayfireDecor(const QColor &accent)
{
    if (activeCompositor() != QLatin1String("wayfire"))
        return;
    if (!WayfireConfig::syncDecorIni(WayfireConfig::userIniPath(), accent))
        qWarning() << "tessera: cannot sync [tessera-decor] colours";
}

void InputSettings::exitSession()
{
    if (activeCompositor() == QLatin1String("wayfire")) {
        // Нельзя pkill -u: это убило бы и вложенные wayfire других сеансов.
        // Завершаем именно композитор, которому принадлежит наш Wayland-сокет.
        const pid_t pid = waylandCompositorPid();
        if (pid > 0 && processCommIs(pid, "wayfire")) {
            if (::kill(pid, SIGTERM) == 0) return;
        }
        qWarning() << "tessera: cannot signal Wayfire via Wayland socket, using loginctl";
        terminateSessionFallback();
        return;
    }

    // labwc: сначала штатная команда, затем — адресно по PID сокета.
    QProcess p;
    p.start(QStringLiteral("labwc"), { QStringLiteral("--exit") });
    const bool labwcExited = p.waitForStarted(500)
        && p.waitForFinished(1500)
        && p.exitStatus() == QProcess::NormalExit
        && p.exitCode() == 0;
    if (labwcExited) return;

    const pid_t pid = waylandCompositorPid();
    if (pid > 0 && processCommIs(pid, "labwc")) {
        if (::kill(pid, SIGTERM) == 0) return;
    }
    terminateSessionFallback();
}

void InputSettings::nextLayout()
{
    ensureWayfireIpc();
    if (m_wayfireIpc && m_wayfireIpc->isConnected()) {
        // Wayfire: переключаем раскладку на уровне композитора через IPC.
        // Так индикатор обновляется даже когда панель не в фокусе,
        // а XKB-опция win_space больше не конфликтует с биндингом Пуска.
        const WayfireIpc::KeyboardState state = m_wayfireIpc->state();
        const int count = state.possibleLayouts.isEmpty()
            ? m_layouts.size() : state.possibleLayouts.size();
        if (count > 1) {
            const int current = state.layoutIndex >= 0 ? state.layoutIndex : m_currentLayoutIndex;
            m_wayfireIpc->setKeyboardLayout((current + 1) % count);
        }
        m_wayfireIpc->requestKeyboardState();
        return;
    }

    ensureWaylandKeyboard();
    if (m_layouts.size() <= 1) return;
    const int nextIdx = (m_currentLayoutIndex + 1) % m_layouts.size();
    m_currentLayoutIndex = nextIdx;
    m_currentLayoutName.clear();
    emit layoutChanged();

    if (!QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive))
        return;

    auto *wl = qGuiApp ? qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>() : nullptr;
    wl_seat *seat = wl ? (wl->seat() ? wl->seat() : wl->lastInputSeat()) : nullptr;
    if (!seat || !m_vkbManager || !m_vkbManager->isActive() || m_keymapData.isEmpty())
        return;

    if (!m_vkbDevice) {
        if (auto *obj = m_vkbManager->create_virtual_keyboard(seat))
            m_vkbDevice = new VirtualKeyboardDevice(obj);
    }
    if (!m_vkbDevice) return;

    if (!m_vkbKeymapSent) {
        QTemporaryFile tf;
        if (tf.open()) {
            tf.write(m_keymapData);
            tf.flush();
            m_vkbDevice->keymap(m_keymapFormat, tf.handle(), static_cast<uint>(m_keymapData.size()));
            m_vkbKeymapSent = true;
        }
    }
    if (m_vkbKeymapSent)
        m_vkbDevice->modifiers(0, 0, 0, static_cast<uint>(nextIdx));
}

void InputSettings::scheduleSave()
{
    m_saveTimer.start();
}

void InputSettings::applyAndSave()
{
    if (activeCompositor() == QLatin1String("wayfire")) {
        const QString uWf = WayfireConfig::userIniPath();
        if (!WayfireConfig::ensureUserIni(uWf, WayfireConfig::systemIniPath())) {
            qWarning() << "tessera: cannot prepare Wayfire config, settings were not saved:" << uWf;
            return;
        }

        QString iniText;
        bool validUtf8 = true;
        if (!IniFile::readTextChecked(uWf, &iniText, &validUtf8)) {
            qWarning() << "tessera: cannot read Wayfire config:" << uWf;
            return;
        }
        if (!validUtf8) {
            qWarning() << "tessera: refusing to rewrite Wayfire config with invalid UTF-8:" << uWf;
            return;
        }

        const QString updatedIni = WayfireConfig::updateIniText(
            iniText,
            m_layouts, m_toggleShortcut,
            m_repeatDelay, m_repeatRate,
            m_pointerSpeed, m_naturalScroll, m_tapToClick,
            m_windowDecorations, m_cursorTheme, m_cursorSize,
            m_windowAnimations, m_pointerDevice);
        QString error;
        if (!IniFile::writeAtomic(uWf, updatedIni, &error))
            qWarning() << "tessera: cannot save Wayfire config:" << error;
        return;
    }

    const QString ud = WayfireConfig::userConfigDir();
    if (!LabwcConfig::ensureUserConfigDir(ud, WayfireConfig::systemConfigDir())) {
        qWarning() << "tessera: cannot prepare labwc config directory:" << ud;
        return;
    }

    const QString envPath = ud + QStringLiteral("/environment");
    QString envText;
    bool envUtf8 = true;
    if (!IniFile::readTextChecked(envPath, &envText, &envUtf8)) {
        qWarning() << "tessera: cannot read labwc environment:" << envPath;
        return;
    }
    if (!envUtf8) {
        qWarning() << "tessera: refusing to rewrite invalid UTF-8 labwc environment:" << envPath;
        return;
    }
    const QString updatedEnv = LabwcConfig::updateEnvironmentText(envText, m_layouts, m_toggleShortcut,
                                                     m_cursorTheme, m_cursorSize);
    if (!IniFile::writeAtomic(envPath, updatedEnv))
        qWarning() << "tessera: cannot save labwc environment:" << envPath;

    const QString rcPath = ud + QStringLiteral("/rc.xml");
    QString rcText;
    bool rcUtf8 = true;
    if (!IniFile::readTextChecked(rcPath, &rcText, &rcUtf8)) {
        qWarning() << "tessera: cannot read labwc rc.xml:" << rcPath;
        return;
    }
    if (!rcUtf8) {
        qWarning() << "tessera: refusing to rewrite invalid UTF-8 labwc rc.xml:" << rcPath;
        return;
    }
    const QString sysRcText = IniFile::readText(WayfireConfig::systemConfigDir() + QStringLiteral("/rc.xml"));
    QString updatedRc = LabwcConfig::updateRcXmlText(rcText,
                                        m_repeatDelay, m_repeatRate,
                                        m_pointerSpeed, m_naturalScroll, m_tapToClick,
                                        m_windowDecorations);
    updatedRc = LabwcConfig::migrateMissingKeybinds(updatedRc, sysRcText);
    updatedRc = LabwcConfig::migrateMissingSections(updatedRc, sysRcText);
    if (!IniFile::writeAtomic(rcPath, updatedRc))
        qWarning() << "tessera: cannot save labwc rc.xml:" << rcPath;

    if (m_reconfigureEnabled && Toplevels::isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP"))) {
        QProcess::startDetached(QStringLiteral("labwc"), { QStringLiteral("--reconfigure") });
        resetVirtualKeyboard();
    }
}

void InputSettings::ensureWaylandKeyboard()
{
    if (m_wlKeyboard || !qGuiApp || !QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive))
        return;

    if (auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        // Вызываем wl_seat_get_keyboard только когда композитор уже выдал keyboard capability
        if (wl_seat *seat = wl->seat(); seat && wl->keyboard()) {
            m_wlKeyboard = wl_seat_get_keyboard(seat);
            if (m_wlKeyboard)
                wl_keyboard_add_listener(m_wlKeyboard, &kKeyboardListener, this);
        }
    }
}

void InputSettings::onWaylandKeymap(uint format, int fd, uint size)
{
    if (fd < 0) return;
    QByteArray buf;
    if (size > 0 && size < 4 * 1024 * 1024) {
        buf.resize(static_cast<int>(size));
        qint64 total = 0;
        while (total < static_cast<qint64>(size)) {
            const ssize_t n = ::read(fd, buf.data() + total, size - static_cast<size_t>(total));
            if (n <= 0) break;
            total += n;
        }
        buf.truncate(static_cast<int>(total));
    }
    ::close(fd);
    if (!buf.isEmpty()) {
        m_keymapFormat = format;
        m_keymapData = buf;
        m_vkbKeymapSent = false;
    }
}

void InputSettings::onWaylandModifiers(uint group)
{
    // Wayfire присылает wl_keyboard.modifiers только сфокусированной поверхности,
    // поэтому для него источник истины — IPC. Для labwc оставляем прежний путь.
    if (m_wayfireIpc && m_wayfireIpc->isConnected())
        return;
    if (m_layouts.isEmpty()) return;
    const int idx = static_cast<int>(group) % m_layouts.size();
    if (idx != m_currentLayoutIndex) {
        m_currentLayoutIndex = idx;
        m_currentLayoutName.clear();
        emit layoutChanged();
    }
}

void InputSettings::ensureWayfireIpc()
{
    if (m_wayfireIpc) {
        if (activeCompositor() == QLatin1String("wayfire"))
            m_wayfireIpc->start();
        return;
    }
    if (activeCompositor() != QLatin1String("wayfire"))
        return;
    // Без IPC-плагина Wayfire не публикует сокет; тогда работает старый
    // механизм через wl_keyboard + virtual-keyboard.
    const QString socketPath = WayfireIpc::deriveSocketPath(
        qEnvironmentVariable("WAYFIRE_SOCKET"),
        qEnvironmentVariable("_WAYFIRE_SOCKET"),
        qEnvironmentVariable("XDG_RUNTIME_DIR"),
        qEnvironmentVariable("WAYLAND_DISPLAY"));
    if (socketPath.isEmpty())
        return;

    m_wayfireIpc = new WayfireIpc(this);
    connect(m_wayfireIpc, &WayfireIpc::keyboardStateChanged,
            this, &InputSettings::onWayfireKeyboardState);
    connect(m_wayfireIpc, &WayfireIpc::connectionChanged, this, [this](bool connected) {
        if (connected) m_wayfireIpc->requestKeyboardState();
    });
    m_wayfireIpc->start();
}

void InputSettings::onWayfireKeyboardState(int layoutIndex, const QString &layout,
                                           const QStringList &possibleLayouts)
{
    Q_UNUSED(possibleLayouts);
    const QString name = layout.trimmed();
    const QString normalized = name.toLower();

    // Индекс в списке настроенных раскладок важнее «сырого» индекса keymap:
    // пользователь может включить не все раскладки, которые знает XKB.
    int index = layoutIndex;
    const int mapped = m_layouts.indexOf(normalized);
    if (mapped >= 0) {
        index = mapped;
    } else if (index < 0) {
        index = m_currentLayoutIndex;
    }
    if (!m_layouts.isEmpty())
        index = qBound(0, index, m_layouts.size() - 1);

    const bool changed = index != m_currentLayoutIndex
        || normalized != m_currentLayoutName.toLower();
    m_currentLayoutIndex = index;
    m_currentLayoutName = name;
    if (changed) {
        qInfo().noquote() << "tessera-layout: indicator" << currentLayoutCode()
                          << "index" << index << "layout" << (name.isEmpty() ? QStringLiteral("unknown") : name);
        emit layoutChanged();
    }
}

void InputSettings::resetVirtualKeyboard()
{
    delete m_vkbDevice;
    m_vkbDevice = nullptr;
    m_vkbKeymapSent = false;
}
