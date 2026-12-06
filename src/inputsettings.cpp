#include "inputsettings.h"
#include "toplevels.h"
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

#ifndef TESSERA_DECOR_PLUGIN_PATH
#define TESSERA_DECOR_PLUGIN_PATH "/usr/lib/wayfire/libtessera-decor.so"
#endif
#ifndef TESSERA_SNAP_PLUGIN_PATH
#define TESSERA_SNAP_PLUGIN_PATH "/usr/lib/wayfire/libtessera-snap.so"
#endif

namespace {

// Путь из CMake и последний известный системный путь: плагин может быть
// собран с другим префиксом, но пакет обычно ставит его сюда.
constexpr auto kKnownDecorPluginPath = "/usr/lib/wayfire/libtessera-decor.so";
constexpr auto kDecorPluginName = "tessera-decor";
constexpr auto kBuiltinDecorPluginName = "decoration";
constexpr auto kKnownSnapPluginPath = "/usr/lib/wayfire/libtessera-snap.so";
constexpr auto kSnapPluginName = "tessera-snap";

QString defaultDecorIgnoreViews()
{
    return QStringLiteral("app_id equals \"io.github.systemdfan.Tessera\"");
}

bool defaultFileExists(const QString &path)
{
    return QFileInfo::exists(path);
}

QString readTextFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

// Читает файл как UTF-8 и сообщает, была ли кодировка корректной.
// Повреждённый UTF-8 нельзя молча переписывать: байты превратятся в U+FFFD.
bool readTextFileChecked(const QString &path, QString *text, bool *validUtf8 = nullptr)
{
    if (text) text->clear();
    if (validUtf8) *validUtf8 = true;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray bytes = f.readAll();
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString decoded = decoder.decode(bytes);
    if (text) *text = decoded;
    if (validUtf8) *validUtf8 = !decoder.hasError();
    return true;
}

// QSaveFile пишет во временный файл в том же каталоге и переименовывает его.
// Это атомарно и всё равно попадает под inotify Wayfire (IN_CREATE/IN_MOVED_TO в каталоге).
bool writeTextFileAtomic(const QString &path, const QString &content, QString *error = nullptr)
{
    auto fail = [&](const QString &reason) {
        if (error) *error = reason;
        return false;
    };
    QFileInfo fi(path);
    if (!fi.dir().mkpath(QStringLiteral(".")))
        return fail(QStringLiteral("cannot create directory %1").arg(fi.dir().absolutePath()));

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("cannot open %1 for writing: %2").arg(path, f.errorString()));
    const QByteArray bytes = content.toUtf8();
    if (f.write(bytes) != bytes.size()) {
        f.cancelWriting();
        return fail(QStringLiteral("short write to %1: %2").arg(path, f.errorString()));
    }
    if (!f.commit())
        return fail(QStringLiteral("cannot commit %1: %2").arg(path, f.errorString()));
    return true;
}

// Старое имя используется в существующем коде; оставляем его как обёртку.
bool writeTextFile(const QString &path, const QString &content)
{
    return writeTextFileAtomic(path, content);
}

bool parseBoolIni(const QString &raw, bool fallback)
{
    const QString v = raw.trimmed().toLower();
    if (v == QLatin1String("true") || v == QLatin1String("yes") || v == QLatin1String("1"))
        return true;
    if (v == QLatin1String("false") || v == QLatin1String("no") || v == QLatin1String("0"))
        return false;
    return fallback;
}

// Разбирает заголовок вида "[section]" и "[section] # comment".
// Возвращает имя секции в нижнем регистре.
bool parseIniHeaderLine(const QString &line, QString *section)
{
    QString trimmed = line.trimmed();
    if (trimmed.startsWith(QChar(0xFEFF)))
        trimmed.remove(0, 1);
    if (!trimmed.startsWith(QLatin1Char('[')))
        return false;
    const int close = trimmed.indexOf(QLatin1Char(']'));
    if (close <= 1)
        return false;
    const QString rest = trimmed.mid(close + 1).trimmed();
    if (!rest.isEmpty() && !rest.startsWith(QLatin1Char('#')) && !rest.startsWith(QLatin1Char(';')))
        return false;
    if (section) *section = trimmed.mid(1, close - 1).trimmed().toLower();
    return true;
}

// Позиция начала комментария в строке INI с учётом кавычек и экранирования.
// Комментарием считаются # или ; в начале строки или после пробела.
int iniCommentStart(const QString &line)
{
    bool escaped = false;
    bool inSingle = false;
    bool inDouble = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (escaped) {
            escaped = false;
            continue;
        }
        if (c == QLatin1Char('\\')) {
            escaped = true;
            continue;
        }
        if (c == QLatin1Char('\'') && !inDouble) {
            inSingle = !inSingle;
            continue;
        }
        if (c == QLatin1Char('"') && !inSingle) {
            inDouble = !inDouble;
            continue;
        }
        if (!inSingle && !inDouble && (c == QLatin1Char('#') || c == QLatin1Char(';'))
            && (i == 0 || line.at(i - 1).isSpace())) {
            return i;
        }
    }
    return -1;
}

// Сохраняет «хвост» заменяемой строки: пробелы и комментарий после значения.
QString iniLineSuffix(const QString &line)
{
    const int comment = iniCommentStart(line);
    if (comment < 0) return {};
    int start = comment;
    while (start > 0 && (line.at(start - 1) == QLatin1Char(' ') || line.at(start - 1) == QLatin1Char('\t')))
        --start;
    return line.mid(start);
}

QString stripIniLineEnding(const QString &line)
{
    if (line.endsWith(QLatin1Char('\r'))) return line.chopped(1);
    return line;
}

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

// Общие значения [animate] для выбранного пользователем режима. Используется
// и при сохранении настроек (updateWayfireIniText), и при миграции старого
// wayfire.ini: реализация анимации всегда пересобирается из режима, поэтому
// устаревшие enabled_for/duration из пользовательского файла не переносятся.
QList<QPair<QString, QString>> wayfireAnimationUpdates(const QString &windowAnimations)
{
    const QString tesseraApp = QStringLiteral("io.github.systemdfan.Tessera");
    const QString normalViews = QStringLiteral(
        "(type equals \"toplevel\" & !(app_id equals \"%1\")) | (type equals \"x-or\" & focusable equals true)")
        .arg(tesseraApp);
    const QString noAnimViews = QStringLiteral(
        "!((type equals \"toplevel\" & !(app_id equals \"%1\")) | (type equals \"x-or\" & focusable equals true) | (type equals \"overlay\"))")
        .arg(tesseraApp);
    const QString animMode = windowAnimations.trimmed().toLower();

    if (animMode == QLatin1String("off")) {
        return {
            { QStringLiteral("open_animation"), QStringLiteral("none") },
            { QStringLiteral("close_animation"), QStringLiteral("none") },
            { QStringLiteral("minimize_animation"), QStringLiteral("none") },
            { QStringLiteral("enabled_for"), QStringLiteral("all") },
            { QStringLiteral("fade_enabled_for"), QStringLiteral("none") },
            { QStringLiteral("zoom_enabled_for"), QStringLiteral("none") },
            { QStringLiteral("fire_enabled_for"), QStringLiteral("none") }
        };
    }
    if (animMode == QLatin1String("simple")) {
        return {
            { QStringLiteral("open_animation"), QStringLiteral("fade") },
            { QStringLiteral("close_animation"), QStringLiteral("fade") },
            { QStringLiteral("minimize_animation"), QStringLiteral("none") },
            { QStringLiteral("enabled_for"), normalViews },
            { QStringLiteral("duration"), QStringLiteral("120ms linear") },
            { QStringLiteral("fade_enabled_for"), QStringLiteral("type equals \"overlay\"") },
            { QStringLiteral("fade_duration"), QStringLiteral("120ms") },
            { QStringLiteral("zoom_enabled_for"), noAnimViews },
            { QStringLiteral("zoom_duration"), QStringLiteral("0ms") },
            { QStringLiteral("fire_enabled_for"), QStringLiteral("none") }
        };
    }
    return {
        { QStringLiteral("open_animation"), QStringLiteral("zoom") },
        { QStringLiteral("close_animation"), QStringLiteral("zoom") },
        { QStringLiteral("minimize_animation"), QStringLiteral("squeezimize") },
        { QStringLiteral("enabled_for"), normalViews },
        { QStringLiteral("duration"), QStringLiteral("180ms circle") },
        { QStringLiteral("fade_enabled_for"), QStringLiteral("type equals \"overlay\"") },
        { QStringLiteral("fade_duration"), QStringLiteral("140ms") },
        { QStringLiteral("zoom_enabled_for"), noAnimViews },
        { QStringLiteral("zoom_duration"), QStringLiteral("0ms") },
        { QStringLiteral("fire_enabled_for"), QStringLiteral("none") }
    };
}

struct IniValue {
    QString section;         // имя в нижнем регистре — для поиска/сравнения
    QString sectionOriginal; // как записано в файле, например output:eDP-1
    QString key;
    QString value;
};

// Последнее значение каждого ключа (Wayfire читает последнюю секцию/ключ).
// order получает ключи в порядке первого появления — так перенос
// пользовательских ключей остаётся предсказуемым.
QHash<QString, IniValue> parseIniValues(const QString &ini, QStringList *order = nullptr)
{
    QHash<QString, IniValue> values;
    QString section;
    QString sectionOriginal;
    for (const QString &raw : ini.split(QLatin1Char('\n'))) {
        const QString line = stripIniLineEnding(raw).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))
            || line.startsWith(QLatin1Char(';')))
            continue;
        if (QString parsedSection; parseIniHeaderLine(line, &parsedSection)) {
            section = parsedSection;
            const int open = line.indexOf(QLatin1Char('['));
            const int close = open >= 0 ? line.indexOf(QLatin1Char(']'), open + 1) : -1;
            sectionOriginal = (open >= 0 && close > open)
                ? line.mid(open + 1, close - open - 1).trimmed()
                : line;
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0 || section.isEmpty()) continue;
        const QString key = line.left(eq).trimmed();
        if (key.isEmpty()) continue;
        QString value = line.mid(eq + 1);
        const int comment = iniCommentStart(value);
        if (comment >= 0) value = value.left(comment);
        value = value.trimmed();

        const QString fullKey = section + QLatin1Char('\x1f') + key.toLower();
        if (order && !values.contains(fullKey)) order->append(fullKey);
        values.insert(fullKey, IniValue{ section, sectionOriginal, key, value });
    }
    return values;
}

bool iniHasSection(const QString &ini, const QString &name)
{
    for (const QString &raw : ini.split(QLatin1Char('\n'))) {
        QString section;
        if (parseIniHeaderLine(stripIniLineEnding(raw), &section) && section == name)
            return true;
    }
    return false;
}

// Переименовывает заголовки [tessera-decor] в [decoration], сохраняя
// окончания строк и хвостовые комментарии.
QString renameDecorSectionHeaders(const QString &ini)
{
    static const QRegularExpression re(
        QStringLiteral("(?im)^([ \\t]*\\[\\s*)tessera-decor(\\s*\\][^\\r\\n]*)(\\r?)$"));
    QString out = ini;
    out.replace(re, QStringLiteral("\\1decoration\\2\\3"));
    return out;
}

const QString kMinimalRcXml = QStringLiteral(
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<labwc_config>\n"
    "  <keyboard>\n"
    "    <repeatDelay>400</repeatDelay>\n"
    "    <repeatRate>25</repeatRate>\n"
    "  </keyboard>\n"
    "  <libinput>\n"
    "    <device category=\"default\">\n"
    "      <pointerSpeed>0.00</pointerSpeed>\n"
    "      <naturalScroll>no</naturalScroll>\n"
    "      <tap>yes</tap>\n"
    "    </device>\n"
    "  </libinput>\n"
    "</labwc_config>\n");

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

    m_availableCursorThemes = discoverCursorThemes();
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

QString InputSettings::userConfigDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/tessera/labwc");
}

QString InputSettings::systemConfigDir()
{
    const QString env = qEnvironmentVariable("TESSERA_SYSTEM_LABWC_DIR");
    return env.isEmpty() ? QStringLiteral("/usr/share/tessera-shell/labwc") : env;
}

QString InputSettings::userWayfireIniPath()
{
    // tessera-session запускает Wayfire с -c на пользовательском файле и экспортирует
    // WAYFIRE_CONFIG_FILE. Пишем именно туда, чтобы изменения применялись без перелогина.
    const QString env = qEnvironmentVariable("WAYFIRE_CONFIG_FILE");
    if (!env.trimmed().isEmpty()) return env;
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/tessera/wayfire.ini");
}

QString InputSettings::systemWayfireIniPath()
{
    const QString env = qEnvironmentVariable("TESSERA_SYSTEM_WAYFIRE_INI");
    if (!env.isEmpty()) return env;
    const QString sys = QStringLiteral("/usr/share/tessera-shell/wayfire/wayfire.ini");
    if (QFileInfo::exists(sys)) return sys;
    if (qGuiApp) {
        const QString rel = QCoreApplication::applicationDirPath() + QStringLiteral("/../share/tessera-shell/wayfire/wayfire.ini");
        if (QFileInfo::exists(rel)) return rel;
    }
    return sys;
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
        return layoutShortLabel(m_currentLayoutName);
    if (m_layouts.isEmpty()) return QStringLiteral("EN");
    const int idx = qBound(0, m_currentLayoutIndex, m_layouts.size() - 1);
    return layoutShortLabel(m_layouts.at(idx));
}

QString InputSettings::layoutShortLabel(const QString &code)
{
    const QString c = code.trimmed().toLower();
    if (c == QLatin1String("us") || c == QLatin1String("gb") || c == QLatin1String("en")
        || c == QLatin1String("english") || c.startsWith(QLatin1String("english")))
        return QStringLiteral("EN");
    if (c == QLatin1String("ua") || c == QLatin1String("ukrainian")
        || c.startsWith(QLatin1String("ukrain")))
        return QStringLiteral("UK");
    if (c == QLatin1String("russian") || c.startsWith(QLatin1String("russian")))
        return QStringLiteral("RU");
    if (c == QLatin1String("german") || c.startsWith(QLatin1String("german")))
        return QStringLiteral("DE");
    if (c == QLatin1String("french") || c.startsWith(QLatin1String("french")))
        return QStringLiteral("FR");
    if (c == QLatin1String("spanish") || c.startsWith(QLatin1String("spanish")))
        return QStringLiteral("ES");
    return c.left(2).toUpper();
}

QString InputSettings::grpOptionForShortcut(const QString &shortcutId)
{
    if (shortcutId == QLatin1String("win_space"))
        return QStringLiteral("grp:win_space_toggle");
    if (shortcutId == QLatin1String("ctrl_shift"))
        return QStringLiteral("grp:ctrl_shift_toggle");
    if (shortcutId == QLatin1String("alt_shift+win_space"))
        return QStringLiteral("grp:alt_shift_toggle,grp:win_space_toggle");
    return QStringLiteral("grp:alt_shift_toggle");
}

bool InputSettings::shortcutUsesWinSpace(const QString &shortcutId)
{
    return shortcutId == QLatin1String("win_space")
        || shortcutId == QLatin1String("alt_shift+win_space");
}

QString InputSettings::wayfireXkbGrpOptions(const QString &shortcutId)
{
    // Super+Space в Wayfire обрабатывается биндингом [command] -> IPC:
    // XKB-опция grp:win_space_toggle вместе с одиночным <super> (Пуск)
    // приводила к тому, что смена раскладки и открытие Пуска конкурировали.
    if (shortcutId == QLatin1String("win_space"))
        return QString();
    if (shortcutId == QLatin1String("ctrl_shift"))
        return QStringLiteral("grp:ctrl_shift_toggle");
    return QStringLiteral("grp:alt_shift_toggle");
}

QString InputSettings::shortcutFromGrpOptions(const QString &options)
{
    bool hasAltShift = false;
    bool hasWinSpace = false;
    bool hasCtrlShift = false;
    for (const QString &part : options.split(',', Qt::SkipEmptyParts)) {
        const QString p = part.trimmed();
        if (p == QLatin1String("grp:alt_shift_toggle")) hasAltShift = true;
        else if (p == QLatin1String("grp:win_space_toggle")) hasWinSpace = true;
        else if (p == QLatin1String("grp:ctrl_shift_toggle")) hasCtrlShift = true;
    }
    if (hasAltShift && hasWinSpace) return QStringLiteral("alt_shift+win_space");
    if (hasWinSpace) return QStringLiteral("win_space");
    if (hasCtrlShift) return QStringLiteral("ctrl_shift");
    return QStringLiteral("alt_shift");
}

QStringList InputSettings::discoverCursorThemes(const QStringList &searchDirs)
{
    QStringList dirs = searchDirs;
    if (dirs.isEmpty()) {
        const QString home = QDir::homePath();
        dirs = {
            QStringLiteral("/usr/share/icons"),
            home + QStringLiteral("/.local/share/icons"),
            home + QStringLiteral("/.icons")
        };
    }

    QSet<QString> seen;
    QStringList themes;
    for (const QString &base : dirs) {
        QDir d(base);
        if (!d.exists()) continue;
        const QFileInfoList entries = d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &fi : entries) {
            if (!QFileInfo::exists(fi.absoluteFilePath() + QStringLiteral("/cursors")))
                continue;
            const QString name = fi.fileName();
            if (!seen.contains(name)) {
                seen.insert(name);
                themes.append(name);
            }
        }
    }
    themes.sort(Qt::CaseInsensitive);
    return themes;
}

InputSettings::EnvConfig InputSettings::parseEnvironmentText(const QString &text)
{
    EnvConfig cfg;
    cfg.layouts = { QStringLiteral("us"), QStringLiteral("ru") };
    cfg.toggleShortcut = QStringLiteral("alt_shift");
    cfg.cursorSize = 24;

    for (const QString &rawLine : text.split('\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        const QString key = line.left(eq).trimmed();
        QString val = line.mid(eq + 1).trimmed();
        if ((val.startsWith('"') && val.endsWith('"')) || (val.startsWith('\'') && val.endsWith('\'')))
            val = val.mid(1, val.size() - 2);

        if (key == QLatin1String("XKB_DEFAULT_LAYOUT")) {
            QStringList parsed;
            for (const QString &item : val.split(',', Qt::SkipEmptyParts)) {
                const QString c = item.trimmed().toLower();
                if (!c.isEmpty() && !parsed.contains(c)) parsed.append(c);
            }
            if (!parsed.isEmpty()) cfg.layouts = parsed;
        } else if (key == QLatin1String("XKB_DEFAULT_OPTIONS")) {
            cfg.toggleShortcut = shortcutFromGrpOptions(val);
        } else if (key == QLatin1String("XCURSOR_THEME")) {
            cfg.cursorTheme = val;
        } else if (key == QLatin1String("XCURSOR_SIZE")) {
            bool ok = false;
            const int sz = val.toInt(&ok);
            if (ok && sz > 0) cfg.cursorSize = qBound(16, sz, 64);
        }
    }
    return cfg;
}

QString InputSettings::updateEnvironmentText(const QString &existing,
                                             const QStringList &layouts,
                                             const QString &shortcutId,
                                             const QString &cursorTheme,
                                             int cursorSize)
{
    QStringList cleanLayouts;
    for (const QString &l : layouts) {
        const QString c = l.trimmed().toLower();
        if (!c.isEmpty() && !cleanLayouts.contains(c)) cleanLayouts.append(c);
    }
    if (cleanLayouts.isEmpty()) cleanLayouts = { QStringLiteral("us") };

    const QString grpStr = grpOptionForShortcut(shortcutId);
    const QString cleanTheme = cursorTheme.trimmed();
    const int cleanSize = cursorSize > 0 ? qBound(16, cursorSize, 64) : 0;

    QStringList lines = existing.isEmpty() ? QStringList{} : existing.split('\n');
    if (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();

    bool wroteLayout = false;
    bool wroteOptions = false;
    bool wroteCursorTheme = false;
    bool wroteCursorSize = false;
    for (QString &line : lines) {
        const QString t = line.trimmed();
        if (t.startsWith('#')) continue;
        const int eq = t.indexOf('=');
        if (eq <= 0) continue;
        const QString key = t.left(eq).trimmed();
        if (key == QLatin1String("XKB_DEFAULT_LAYOUT")) {
            line = QStringLiteral("XKB_DEFAULT_LAYOUT=") + cleanLayouts.join(',');
            wroteLayout = true;
        } else if (key == QLatin1String("XKB_DEFAULT_OPTIONS")) {
            QString val = t.mid(eq + 1).trimmed();
            QStringList kept;
            for (const QString &opt : val.split(',', Qt::SkipEmptyParts)) {
                const QString o = opt.trimmed();
                if (!o.startsWith(QLatin1String("grp:"))) kept.append(o);
            }
            for (const QString &g : grpStr.split(',', Qt::SkipEmptyParts))
                kept.append(g);
            line = QStringLiteral("XKB_DEFAULT_OPTIONS=") + kept.join(',');
            wroteOptions = true;
        } else if (key == QLatin1String("XCURSOR_THEME") && !cleanTheme.isEmpty()) {
            line = QStringLiteral("XCURSOR_THEME=") + cleanTheme;
            wroteCursorTheme = true;
        } else if (key == QLatin1String("XCURSOR_SIZE") && cleanSize > 0) {
            line = QStringLiteral("XCURSOR_SIZE=") + QString::number(cleanSize);
            wroteCursorSize = true;
        }
    }

    if (!wroteLayout)
        lines.append(QStringLiteral("XKB_DEFAULT_LAYOUT=") + cleanLayouts.join(','));
    if (!wroteOptions)
        lines.append(QStringLiteral("XKB_DEFAULT_OPTIONS=") + grpStr);
    if (!cleanTheme.isEmpty() && !wroteCursorTheme)
        lines.append(QStringLiteral("XCURSOR_THEME=") + cleanTheme);
    if (cleanSize > 0 && !wroteCursorSize)
        lines.append(QStringLiteral("XCURSOR_SIZE=") + QString::number(cleanSize));

    return lines.join('\n') + '\n';
}

InputSettings::RcConfig InputSettings::parseRcXmlText(const QString &xml)
{
    RcConfig cfg;
    if (xml.trimmed().isEmpty()) return cfg;

    auto extractTag = [&](const QString &block, const QString &tag) -> QString {
        const QRegularExpression re(QStringLiteral("<%1>\\s*([^<\\s]+)\\s*</%1>").arg(tag));
        const auto m = re.match(block);
        return m.hasMatch() ? m.captured(1).trimmed() : QString();
    };

    const QRegularExpression kbRe(QStringLiteral("<keyboard\\b[^>]*>([\\s\\S]*?)</keyboard>"));
    if (const auto m = kbRe.match(xml); m.hasMatch()) {
        const QString kb = m.captured(1);
        bool ok = false;
        if (const int d = extractTag(kb, QStringLiteral("repeatDelay")).toInt(&ok); ok)
            cfg.repeatDelay = qBound(150, d, 1000);
        if (const int r = extractTag(kb, QStringLiteral("repeatRate")).toInt(&ok); ok)
            cfg.repeatRate = qBound(10, r, 80);
    }

    const QRegularExpression liRe(QStringLiteral("<libinput\\b[^>]*>([\\s\\S]*?)</libinput>"));
    if (const auto m = liRe.match(xml); m.hasMatch()) {
        const QString li = m.captured(1);
        const QRegularExpression devRe(QStringLiteral("<device\\b[^>]*>([\\s\\S]*?)</device>"));
        if (const auto dm = devRe.match(li); dm.hasMatch()) {
            const QString dev = dm.captured(1);
            bool ok = false;
            if (const double sp = extractTag(dev, QStringLiteral("pointerSpeed")).toDouble(&ok); ok)
                cfg.pointerSpeed = qBound(-1.0, sp, 1.0);
            const QString nat = extractTag(dev, QStringLiteral("naturalScroll")).toLower();
            if (nat == QLatin1String("yes") || nat == QLatin1String("true") || nat == QLatin1String("1"))
                cfg.naturalScroll = true;
            else if (nat == QLatin1String("no") || nat == QLatin1String("false") || nat == QLatin1String("0"))
                cfg.naturalScroll = false;

            const QString tap = extractTag(dev, QStringLiteral("tap")).toLower();
            if (tap == QLatin1String("yes") || tap == QLatin1String("true") || tap == QLatin1String("1"))
                cfg.tapToClick = true;
            else if (tap == QLatin1String("no") || tap == QLatin1String("false") || tap == QLatin1String("0"))
                cfg.tapToClick = false;
        }
    }

    const QRegularExpression wrRe(QStringLiteral("<windowRule\\b([^>]*)/\\s*>"));
    const QRegularExpression idAttrRe(QStringLiteral("\\bidentifier\\s*=\\s*[\"']([^\"']*)[\"']"));
    const QRegularExpression decAttrRe(QStringLiteral("\\bserverDecoration\\s*=\\s*[\"']([^\"']*)[\"']"));
    auto it = wrRe.globalMatch(xml);
    while (it.hasNext()) {
        const QString attrs = it.next().captured(1);
        const auto idMatch = idAttrRe.match(attrs);
        const auto decMatch = decAttrRe.match(attrs);
        if (idMatch.hasMatch() && decMatch.hasMatch() && idMatch.captured(1) == QLatin1String("*")) {
            const QString val = decMatch.captured(1).trimmed().toLower();
            if (val == QLatin1String("no") || val == QLatin1String("false") || val == QLatin1String("0"))
                cfg.windowDecorations = false;
            else if (val == QLatin1String("yes") || val == QLatin1String("true") || val == QLatin1String("1") || val == QLatin1String("default"))
                cfg.windowDecorations = true;
        }
    }
    return cfg;
}

static QString upsertXmlTag(QString block, const QString &tag, const QString &value, const QString &indent)
{
    const QRegularExpression re(QStringLiteral("<%1>[^<]*</%1>").arg(tag));
    const QString replacement = QStringLiteral("<%1>%2</%1>").arg(tag, value);
    if (re.match(block).hasMatch()) {
        block.replace(re, replacement);
        return block;
    }
    return QStringLiteral("\n") + indent + replacement + block;
}

static QString updateWindowDecorationsRule(QString xml, bool windowDecorations)
{
    const QRegularExpression ruleLineRe(QStringLiteral("[ \\t]*<windowRule\\b([^>]*)/\\s*>[ \\t]*\\r?\\n?"));
    const QRegularExpression idAttrRe(QStringLiteral("\\bidentifier\\s*=\\s*[\"']\\*[\"']"));
    const QRegularExpression decAttrRe(QStringLiteral("\\bserverDecoration\\s*=\\s*[\"'][^\"']*[\"']"));

    // Убираем прежнее правило identifier="*" serverDecoration="..." (не трогая прочие правила)
    QString cleaned;
    qsizetype lastPos = 0;
    auto it = ruleLineRe.globalMatch(xml);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString attrs = m.captured(1);
        if (idAttrRe.match(attrs).hasMatch() && decAttrRe.match(attrs).hasMatch()) {
            cleaned.append(QStringView(xml).mid(lastPos, m.capturedStart() - lastPos));
            lastPos = m.capturedEnd();
        }
    }
    cleaned.append(QStringView(xml).mid(lastPos));
    xml = cleaned;

    if (!windowDecorations) {
        const QString ruleLine = QStringLiteral("    <windowRule identifier=\"*\" serverDecoration=\"no\" />\n");
        const QRegularExpression wrsRe(QStringLiteral("(<windowRules\\b[^>]*>)([\\s\\S]*?)(</windowRules>)"));
        if (const auto wm = wrsRe.match(xml); wm.hasMatch()) {
            QString inner = wm.captured(2);
            if (!inner.isEmpty() && !inner.endsWith('\n'))
                inner.append('\n');
            inner.append(QStringLiteral("    <windowRule identifier=\"*\" serverDecoration=\"no\" />\n  "));
            xml.replace(wm.capturedStart(), wm.capturedLength(), wm.captured(1) + inner + wm.captured(3));
        } else {
            const QString block = QStringLiteral("  <windowRules>\n") + ruleLine + QStringLiteral("  </windowRules>\n</labwc_config>");
            if (xml.contains(QLatin1String("</labwc_config>")))
                xml.replace(QStringLiteral("</labwc_config>"), block);
            else
                xml.append(QStringLiteral("\n  <windowRules>\n") + ruleLine + QStringLiteral("  </windowRules>\n"));
        }
    }
    return xml;
}

QString InputSettings::updateRcXmlText(const QString &existingXml,
                                       int repeatDelay,
                                       int repeatRate,
                                       double pointerSpeed,
                                       bool naturalScroll,
                                       bool tapToClick,
                                       bool windowDecorations)
{
    QString xml = existingXml.trimmed().isEmpty() ? kMinimalRcXml : existingXml;

    const QString delayStr = QString::number(qBound(150, repeatDelay, 1000));
    const QString rateStr = QString::number(qBound(10, repeatRate, 80));
    const QString speedStr = QString::number(qBound(-1.0, pointerSpeed, 1.0), 'f', 2);
    const QString natStr = naturalScroll ? QStringLiteral("yes") : QStringLiteral("no");
    const QString tapStr = tapToClick ? QStringLiteral("yes") : QStringLiteral("no");

    // 1. <keyboard>: обновляем repeatDelay / repeatRate, сохраняя все keybind
    const QRegularExpression kbRe(QStringLiteral("(<keyboard\\b[^>]*>)([\\s\\S]*?)(</keyboard>)"));
    if (const auto m = kbRe.match(xml); m.hasMatch()) {
        QString inner = m.captured(2);
        inner = upsertXmlTag(inner, QStringLiteral("repeatRate"), rateStr, QStringLiteral("    "));
        inner = upsertXmlTag(inner, QStringLiteral("repeatDelay"), delayStr, QStringLiteral("    "));
        xml.replace(m.capturedStart(), m.capturedLength(), m.captured(1) + inner + m.captured(3));
    } else {
        const QString kbBlock = QStringLiteral("  <keyboard>\n    <repeatDelay>%1</repeatDelay>\n    <repeatRate>%2</repeatRate>\n  </keyboard>\n</labwc_config>")
            .arg(delayStr, rateStr);
        xml.replace(QStringLiteral("</labwc_config>"), kbBlock);
    }

    // 2. <libinput><device category="default">: обновляем pointerSpeed, naturalScroll, tap
    const QRegularExpression liRe(QStringLiteral("(<libinput\\b[^>]*>)([\\s\\S]*?)(</libinput>)"));
    if (const auto lm = liRe.match(xml); lm.hasMatch()) {
        QString liInner = lm.captured(2);
        const QRegularExpression devRe(QStringLiteral("(<device\\b[^>]*>)([\\s\\S]*?)(</device>)"));
        if (const auto dm = devRe.match(liInner); dm.hasMatch()) {
            QString devInner = dm.captured(2);
            devInner = upsertXmlTag(devInner, QStringLiteral("tap"), tapStr, QStringLiteral("      "));
            devInner = upsertXmlTag(devInner, QStringLiteral("naturalScroll"), natStr, QStringLiteral("      "));
            devInner = upsertXmlTag(devInner, QStringLiteral("pointerSpeed"), speedStr, QStringLiteral("      "));
            liInner.replace(dm.capturedStart(), dm.capturedLength(), dm.captured(1) + devInner + dm.captured(3));
        } else {
            liInner += QStringLiteral("\n    <device category=\"default\">\n"
                                      "      <pointerSpeed>%1</pointerSpeed>\n"
                                      "      <naturalScroll>%2</naturalScroll>\n"
                                      "      <tap>%3</tap>\n"
                                      "    </device>\n  ")
                .arg(speedStr, natStr, tapStr);
        }
        xml.replace(lm.capturedStart(), lm.capturedLength(), lm.captured(1) + liInner + lm.captured(3));
    } else {
        const QString liBlock = QStringLiteral(
            "  <libinput>\n"
            "    <device category=\"default\">\n"
            "      <pointerSpeed>%1</pointerSpeed>\n"
            "      <naturalScroll>%2</naturalScroll>\n"
            "      <tap>%3</tap>\n"
            "    </device>\n"
            "  </libinput>\n"
            "</labwc_config>")
            .arg(speedStr, natStr, tapStr);
        xml.replace(QStringLiteral("</labwc_config>"), liBlock);
    }

    // 3. <windowRules>: серверные заголовки окон
    xml = updateWindowDecorationsRule(xml, windowDecorations);

    return xml;
}

QString InputSettings::migrateMissingKeybinds(const QString &userXml, const QString &systemXml)
{
    if (userXml.trimmed().isEmpty() || systemXml.trimmed().isEmpty())
        return userXml;

    const QRegularExpression kbBlockRe(QStringLiteral("<keybind\\b([^>]*)>[\\s\\S]*?</keybind>"));
    const QRegularExpression keyAttrRe(QStringLiteral("\\bkey\\s*=\\s*[\"']([^\"']+)[\"']"));

    QSet<QString> existingKeys;
    auto userIt = kbBlockRe.globalMatch(userXml);
    while (userIt.hasNext()) {
        const auto m = userIt.next();
        if (const auto km = keyAttrRe.match(m.captured(1)); km.hasMatch())
            existingKeys.insert(km.captured(1).trimmed().toLower());
    }

    QStringList missingBlocks;
    auto sysIt = kbBlockRe.globalMatch(systemXml);
    while (sysIt.hasNext()) {
        const auto m = sysIt.next();
        if (const auto km = keyAttrRe.match(m.captured(1)); km.hasMatch()) {
            const QString normKey = km.captured(1).trimmed().toLower();
            if (!existingKeys.contains(normKey)) {
                existingKeys.insert(normKey);
                missingBlocks.append(QStringLiteral("    ") + m.captured(0).trimmed());
            }
        }
    }

    if (missingBlocks.isEmpty())
        return userXml;

    const QString insertion = missingBlocks.join(QLatin1Char('\n')) + QLatin1Char('\n');
    const int closeKbIdx = userXml.indexOf(QStringLiteral("</keyboard>"));
    if (closeKbIdx >= 0) {
        QString out = userXml;
        QString prefix = QStringLiteral("\n");
        if (closeKbIdx > 0 && out.at(closeKbIdx - 1) == QLatin1Char('\n'))
            prefix.clear();
        const int lineStart = out.lastIndexOf(QLatin1Char('\n'), closeKbIdx) + 1;
        const bool indentOnlyBeforeClose = out.mid(lineStart, closeKbIdx - lineStart).trimmed().isEmpty();
        const int insertPos = indentOnlyBeforeClose ? lineStart : closeKbIdx;
        if (insertPos > 0 && out.at(insertPos - 1) != QLatin1Char('\n'))
            prefix = QStringLiteral("\n");
        else
            prefix.clear();
        out.insert(insertPos, prefix + insertion);
        return out;
    }

    const int closeRootIdx = userXml.indexOf(QStringLiteral("</labwc_config>"));
    if (closeRootIdx >= 0) {
        QString out = userXml;
        out.insert(closeRootIdx, QStringLiteral("  <keyboard>\n") + insertion + QStringLiteral("  </keyboard>\n"));
        return out;
    }

    return userXml + QStringLiteral("\n  <keyboard>\n") + insertion + QStringLiteral("  </keyboard>\n");
}

QString InputSettings::migrateMissingSections(const QString &userXml, const QString &systemXml)
{
    if (userXml.trimmed().isEmpty() || systemXml.trimmed().isEmpty())
        return userXml;

    QString out = userXml;
    for (const QLatin1String tag : { QLatin1String("snapping"), QLatin1String("regions") }) {
        const QRegularExpression re(QStringLiteral("<%1\\b[^>]*>[\\s\\S]*?</%1>").arg(tag));
        if (re.match(out).hasMatch())
            continue;
        const auto sysMatch = re.match(systemXml);
        if (!sysMatch.hasMatch())
            continue;
        const QString block = QStringLiteral("  ") + sysMatch.captured(0).trimmed() + QLatin1Char('\n');
        const int closeRootIdx = out.indexOf(QStringLiteral("</labwc_config>"));
        if (closeRootIdx >= 0)
            out.insert(closeRootIdx, block);
        else
            out.append(QLatin1Char('\n') + block);
    }
    return out;
}

bool InputSettings::migrateUserRcXml(const QString &userDir, const QString &systemDir)
{
    const QString userRc = userDir + QStringLiteral("/rc.xml");
    const QString sysRc = systemDir + QStringLiteral("/rc.xml");
    if (!QFileInfo::exists(userRc) || !QFileInfo::exists(sysRc))
        return false;

    const QString existing = readTextFile(userRc);
    const QString sysText = readTextFile(sysRc);
    QString migrated = migrateMissingKeybinds(existing, sysText);
    migrated = migrateMissingSections(migrated, sysText);
    if (migrated == existing)
        return true;
    return writeTextFile(userRc, migrated);
}

bool InputSettings::ensureUserConfigDir(const QString &userDir, const QString &systemDir)
{
    QDir ud(userDir);
    if (QFileInfo::exists(ud.filePath(QStringLiteral("rc.xml"))))
        return true;

    if (!ud.mkpath(QStringLiteral("."))) return false;

    QDir sd(systemDir);
    if (sd.exists()) {
        const QFileInfoList files = sd.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
        for (const QFileInfo &fi : files) {
            const QString dst = ud.filePath(fi.fileName());
            if (!QFileInfo::exists(dst)) {
                QFile::copy(fi.absoluteFilePath(), dst);
                QFile::setPermissions(dst, fi.permissions());
            }
        }
    }

    if (!QFileInfo::exists(ud.filePath(QStringLiteral("rc.xml")))) {
        if (!writeTextFile(ud.filePath(QStringLiteral("rc.xml")), kMinimalRcXml))
            return false;
    }
    return true;
}

InputSettings::WayfireConfig InputSettings::parseWayfireIniText(const QString &ini)
{
    WayfireConfig cfg;
    cfg.env.layouts = { QStringLiteral("us"), QStringLiteral("ru") };
    cfg.env.toggleShortcut = QStringLiteral("alt_shift");
    cfg.env.cursorSize = 24;

    QString section;
    QString openAnim = QStringLiteral("zoom");
    QString closeAnim = QStringLiteral("zoom");
    bool hasAltShift = false;
    bool hasCtrlShift = false;
    bool hasWinSpaceBinding = false;

    for (const QString &rawLine : ini.split('\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith(';')) continue;
        if (QString parsedSection; parseIniHeaderLine(line, &parsedSection)) {
            section = parsedSection;
            continue;
        }
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        const QString key = line.left(eq).trimmed().toLower();
        const QString val = line.mid(eq + 1).trimmed();

        if (section == QLatin1String("input")) {
            if (key == QLatin1String("xkb_layout")) {
                QStringList parsed;
                for (const QString &item : val.split(',', Qt::SkipEmptyParts)) {
                    const QString c = item.trimmed().toLower();
                    if (!c.isEmpty() && !parsed.contains(c)) parsed.append(c);
                }
                if (!parsed.isEmpty()) cfg.env.layouts = parsed;
            } else if (key == QLatin1String("xkb_options")) {
                cfg.env.toggleShortcut = shortcutFromGrpOptions(val);
                for (const QString &part : val.split(',', Qt::SkipEmptyParts)) {
                    const QString p = part.trimmed();
                    if (p == QLatin1String("grp:alt_shift_toggle")) hasAltShift = true;
                    else if (p == QLatin1String("grp:ctrl_shift_toggle")) hasCtrlShift = true;
                }
            } else if (key == QLatin1String("kb_repeat_delay")) {
                bool ok = false;
                if (const int d = val.toInt(&ok); ok) cfg.rc.repeatDelay = qBound(150, d, 1000);
            } else if (key == QLatin1String("kb_repeat_rate")) {
                bool ok = false;
                if (const int r = val.toInt(&ok); ok) cfg.rc.repeatRate = qBound(10, r, 80);
            } else if (key == QLatin1String("mouse_cursor_speed")) {
                bool ok = false;
                if (const double sp = val.toDouble(&ok); ok) {
                    cfg.mousePointerSpeed = qBound(-1.0, sp, 1.0);
                    cfg.hasMousePointerSpeed = true;
                }
            } else if (key == QLatin1String("touchpad_cursor_speed")) {
                bool ok = false;
                if (const double sp = val.toDouble(&ok); ok) {
                    cfg.touchpadPointerSpeed = qBound(-1.0, sp, 1.0);
                    cfg.hasTouchpadPointerSpeed = true;
                }
            } else if (key == QLatin1String("natural_scroll")) {
                cfg.touchpadNaturalScroll = parseBoolIni(val, cfg.touchpadNaturalScroll);
                cfg.hasTouchpadNaturalScroll = true;
            } else if (key == QLatin1String("mouse_natural_scroll")) {
                cfg.mouseNaturalScroll = parseBoolIni(val, cfg.mouseNaturalScroll);
                cfg.hasMouseNaturalScroll = true;
            } else if (key == QLatin1String("tap_to_click")) {
                cfg.rc.tapToClick = parseBoolIni(val, cfg.rc.tapToClick);
            } else if (key == QLatin1String("cursor_theme")) {
                if (val != QLatin1String("default")) cfg.env.cursorTheme = val;
            } else if (key == QLatin1String("cursor_size")) {
                bool ok = false;
                if (const int sz = val.toInt(&ok); ok && sz > 0) cfg.env.cursorSize = qBound(16, sz, 64);
            }
        } else if (section == QLatin1String("decoration")
                   || section == QLatin1String("tessera-decor")) {
            if (key == QLatin1String("ignore_views")) {
                // Wayfire принимает только all/none или выражения matcher.
                // all = скрыть заголовки у всех окон; none (и любое выражение) = оставить.
                cfg.rc.windowDecorations = val.trimmed().toLower() != QLatin1String("all");
            }
        } else if (section == QLatin1String("animate")) {
            if (key == QLatin1String("open_animation")) openAnim = val.trimmed().toLower();
            else if (key == QLatin1String("close_animation")) closeAnim = val.trimmed().toLower();
        } else if (section == QLatin1String("command")) {
            if (key == QLatin1String("binding_layout_next")) {
                const QString v = val.trimmed().toLower();
                hasWinSpaceBinding = v.contains(QLatin1String("key_space"))
                    && v.contains(QLatin1String("super"));
            }
        }
    }

    // Super+Space вынесен в [command], поэтому восстанавливаем комбинацию
    // «Alt+Shift + Win+Space» из двух источников: xkb_options и биндинга.
    if (hasWinSpaceBinding) {
        if (hasAltShift) cfg.env.toggleShortcut = QStringLiteral("alt_shift+win_space");
        else if (hasCtrlShift) cfg.env.toggleShortcut = QStringLiteral("ctrl_shift");
        else cfg.env.toggleShortcut = QStringLiteral("win_space");
    }

    if (openAnim == QLatin1String("none") && closeAnim == QLatin1String("none"))
        cfg.windowAnimations = QStringLiteral("off");
    else if (openAnim == QLatin1String("fade") && closeAnim == QLatin1String("fade"))
        cfg.windowAnimations = QStringLiteral("simple");
    else
        cfg.windowAnimations = QStringLiteral("normal");

    if (cfg.hasTouchpadPointerSpeed)
        cfg.rc.pointerSpeed = cfg.touchpadPointerSpeed;
    else if (cfg.hasMousePointerSpeed)
        cfg.rc.pointerSpeed = cfg.mousePointerSpeed;
    if (cfg.hasTouchpadNaturalScroll)
        cfg.rc.naturalScroll = cfg.touchpadNaturalScroll;
    else if (cfg.hasMouseNaturalScroll)
        cfg.rc.naturalScroll = cfg.mouseNaturalScroll;

    return cfg;
}

QString InputSettings::updateWayfireIniSection(const QString &existingIni,
                                                const QString &section,
                                                const QList<QPair<QString, QString>> &updates)
{
    if (updates.isEmpty()) return existingIni;

    const bool hasCrLf = existingIni.contains(QLatin1String("\r\n"));
    QString text = hasCrLf ? QString(existingIni).replace(QLatin1String("\r\n"), QLatin1String("\n"))
                           : existingIni;
    const bool hadBom = text.startsWith(QChar(0xFEFF));
    if (hadBom) text.remove(0, 1);

    QStringList lines = text.isEmpty() ? QStringList{} : text.split('\n');
    if (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();

    const QString secLower = section.trimmed().toLower();
    int secStart = -1;
    int secEnd = lines.size();

    // Wayfire читает последнюю секцию с таким именем, поэтому правим последнюю,
    // а не первую: иначе изменение может быть затенено дубликатом.
    for (int i = 0; i < lines.size(); ++i) {
        QString curSec;
        if (!parseIniHeaderLine(stripIniLineEnding(lines.at(i)), &curSec)) continue;
        if (curSec == secLower) {
            secStart = i;
            secEnd = lines.size();
        } else if (secStart >= 0 && secEnd == lines.size()) {
            secEnd = i;
        }
    }

    if (secStart < 0) {
        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
            lines.append(QString());
        lines.append(QStringLiteral("[%1]").arg(section));
        for (const auto &kv : updates)
            lines.append(QStringLiteral("%1 = %2").arg(kv.first, kv.second));
        QString out = lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
        if (hasCrLf) out.replace(QLatin1String("\n"), QLatin1String("\r\n"));
        if (hadBom) out.prepend(QChar(0xFEFF));
        return out;
    }

    QSet<QString> handled;
    for (int i = secStart + 1; i < secEnd; ++i) {
        const QString raw = stripIniLineEnding(lines.at(i));
        const QString t = raw.trimmed();
        if (t.isEmpty() || t.startsWith('#') || t.startsWith(';')) continue;
        const int eq = t.indexOf('=');
        if (eq <= 0) continue;
        const QString keyLower = t.left(eq).trimmed().toLower();
        for (const auto &kv : updates) {
            if (kv.first.toLower() == keyLower) {
                lines[i] = QStringLiteral("%1 = %2").arg(kv.first, kv.second) + iniLineSuffix(raw);
                handled.insert(keyLower);
                break;
            }
        }
    }

    int insertPos = secEnd;
    while (insertPos > secStart + 1 && lines.at(insertPos - 1).trimmed().isEmpty())
        --insertPos;

    for (const auto &kv : updates) {
        if (!handled.contains(kv.first.toLower())) {
            lines.insert(insertPos, QStringLiteral("%1 = %2").arg(kv.first, kv.second));
            ++insertPos;
        }
    }

    QString out = lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
    if (hasCrLf) out.replace(QLatin1String("\n"), QLatin1String("\r\n"));
    if (hadBom) out.prepend(QChar(0xFEFF));
    return out;
}

QString InputSettings::updateWayfireIniText(const QString &existingIni,
                                             const QStringList &layouts,
                                             const QString &shortcutId,
                                             int repeatDelay,
                                             int repeatRate,
                                             double pointerSpeed,
                                             bool naturalScroll,
                                             bool tapToClick,
                                             bool windowDecorations,
                                             const QString &cursorTheme,
                                             int cursorSize,
                                             const QString &windowAnimations,
                                             const QString &pointerDevice)
{
    QStringList cleanLayouts;
    for (const QString &l : layouts) {
        const QString c = l.trimmed().toLower();
        if (!c.isEmpty() && !cleanLayouts.contains(c)) cleanLayouts.append(c);
    }
    if (cleanLayouts.isEmpty()) cleanLayouts = { QStringLiteral("us") };

    // Сохраняем пользовательские XKB-опции вне grp:*, если они уже были в [input]
    QString existingOpts;
    bool inInput = false;
    for (const QString &raw : existingIni.split('\n')) {
        const QString t = raw.trimmed();
        if (QString parsedSection; parseIniHeaderLine(t, &parsedSection)) {
            inInput = parsedSection == QLatin1String("input");
            continue;
        }
        if (!inInput || t.isEmpty() || t.startsWith('#')) continue;
        const int eq = t.indexOf('=');
        if (eq > 0 && t.left(eq).trimmed().toLower() == QLatin1String("xkb_options"))
            existingOpts = t.mid(eq + 1).trimmed();
    }
    QStringList keptOpts;
    for (const QString &opt : existingOpts.split(',', Qt::SkipEmptyParts)) {
        const QString o = opt.trimmed();
        if (!o.startsWith(QLatin1String("grp:"))) keptOpts.append(o);
    }
    const QString grpStr = wayfireXkbGrpOptions(shortcutId);
    for (const QString &g : grpStr.split(',', Qt::SkipEmptyParts))
        keptOpts.append(g);

    const QString speedStr = QString::number(qBound(-1.0, pointerSpeed, 1.0), 'f', 2);
    const QString natStr = naturalScroll ? QStringLiteral("true") : QStringLiteral("false");
    const QString tapStr = tapToClick ? QStringLiteral("true") : QStringLiteral("false");

    QList<QPair<QString, QString>> inputUpdates = {
        { QStringLiteral("xkb_layout"), cleanLayouts.join(',') },
        { QStringLiteral("xkb_options"), keptOpts.join(',') },
        { QStringLiteral("kb_repeat_delay"), QString::number(qBound(150, repeatDelay, 1000)) },
        { QStringLiteral("kb_repeat_rate"), QString::number(qBound(10, repeatRate, 80)) },
        { QStringLiteral("tap_to_click"), tapStr }
    };

    // Мышь и тачпад независимы: обновляем только ключи выбранного устройства,
    // чтобы сохранение анимаций или раскладки не затирало второе устройство.
    const QString device = pointerDevice.trimmed().toLower();
    const bool updateMouse = device == QLatin1String("mouse") || device == QLatin1String("both");
    const bool updateTouchpad = device != QLatin1String("mouse");
    if (updateMouse) {
        inputUpdates.append({ QStringLiteral("mouse_cursor_speed"), speedStr });
        inputUpdates.append({ QStringLiteral("mouse_natural_scroll"), natStr });
    }
    if (updateTouchpad) {
        inputUpdates.append({ QStringLiteral("touchpad_cursor_speed"), speedStr });
        inputUpdates.append({ QStringLiteral("natural_scroll"), natStr });
    }
    if (!cursorTheme.trimmed().isEmpty())
        inputUpdates.append({ QStringLiteral("cursor_theme"), cursorTheme.trimmed() });
    if (cursorSize > 0)
        inputUpdates.append({ QStringLiteral("cursor_size"), QString::number(qBound(16, cursorSize, 64)) });

    QString out = updateWayfireIniSection(existingIni, QStringLiteral("input"), inputUpdates);

    const QString tesseraApp = QStringLiteral("io.github.systemdfan.Tessera");
    const QString normalViews = QStringLiteral(
        "(type equals \"toplevel\" & !(app_id equals \"%1\")) | (type equals \"x-or\" & focusable equals true)")
        .arg(tesseraApp);
    const QString ignoreViews = windowDecorations
        ? QStringLiteral("app_id equals \"%1\"").arg(tesseraApp)
        : QStringLiteral("all");
    out = updateWayfireIniSection(out, wayfireDecorSection(existingIni), {
        { QStringLiteral("ignore_views"), ignoreViews }
    });

    // Wayfire animate.cpp оставляет desired_effect_name пустым, если ни один matcher
    // не совпал, и пишет "Unknown animation type: \"\"". Поэтому для окон, которые
    // намеренно исключены из обычных анимаций (Tessera, layer-shell), задаём
    // zoom-фолбэк длительностью 0 мс: эффект не виден, но лог чистый.
    out = updateWayfireIniSection(out, QStringLiteral("animate"),
                                  wayfireAnimationUpdates(windowAnimations));

    // Super+Space: не XKB-опция, а биндинг Wayfire, который через IPC меняет
    // раскладку. Так одиночный <super> (Пуск) не срабатывает на combos.
    const bool wantsWinSpace = shortcutUsesWinSpace(shortcutId);
    out = updateWayfireIniSection(out, QStringLiteral("command"), {
        { QStringLiteral("binding_layout_next"),
          wantsWinSpace ? QStringLiteral("<super> KEY_SPACE") : QStringLiteral("none") },
        { QStringLiteral("command_layout_next"), QStringLiteral("tessera-shell layout-next") }
    });
    return out;
}

bool InputSettings::wayfireIniUsable(const QString &ini)
{
    if (ini.trimmed().isEmpty()) return false;
    QString section;
    bool hasAutostart = false;
    bool hasCore = false;
    bool hasPlugins = false;
    for (const QString &raw : ini.split('\n')) {
        const QString line = raw.trimmed();
        if (QString parsed; parseIniHeaderLine(line, &parsed)) {
            section = parsed;
            if (section == QLatin1String("autostart")) hasAutostart = true;
            else if (section == QLatin1String("core")) hasCore = true;
            continue;
        }
        if (section == QLatin1String("core")) {
            const int eq = line.indexOf(QLatin1Char('='));
            if (eq > 0 && line.left(eq).trimmed().toLower() == QLatin1String("plugins"))
                hasPlugins = true;
        }
    }
    // Без [core]/plugins и [autostart] Wayfire не запустит tessera-shell
    // или стартует с чужим набором плагинов — такой конфиг не считается рабочим.
    return hasCore && hasPlugins && hasAutostart;
}

int InputSettings::wayfireConfigVersion(const QString &ini)
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*#\\s*tessera-config-version\\s*=\\s*(\\d+)"));
    for (const QString &raw : ini.split(QLatin1Char('\n'))) {
        const auto m = re.match(stripIniLineEnding(raw));
        if (!m.hasMatch()) continue;
        bool ok = false;
        const int version = m.captured(1).toInt(&ok);
        return ok ? version : 0;
    }
    return 0; // файл без маркера — самая старая версия
}

bool InputSettings::tesseraDecorPluginInstalled(const FileExistsFn &exists)
{
    const auto check = exists ? exists : FileExistsFn{ defaultFileExists };
    if (check(QStringLiteral(TESSERA_DECOR_PLUGIN_PATH)))
        return true;
    return check(QString::fromLatin1(kKnownDecorPluginPath));
}

QString InputSettings::wayfireDecorSection(const QString &ini)
{
    const QHash<QString, IniValue> values = parseIniValues(ini);
    const QString plugins = values.value(QStringLiteral("core") + QLatin1Char('\x1f')
                                         + QStringLiteral("plugins")).value;
    const QStringList tokens = plugins.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &token : tokens) {
        if (token.compare(QLatin1String(kDecorPluginName), Qt::CaseInsensitive) == 0)
            return QString::fromLatin1(kDecorPluginName);
    }
    // Плагин ещё не в plugins, но секция уже есть (например, после ручной правки).
    if (iniHasSection(ini, QString::fromLatin1(kDecorPluginName)))
        return QString::fromLatin1(kDecorPluginName);
    return QString::fromLatin1(kBuiltinDecorPluginName);
}

bool InputSettings::tesseraSnapPluginInstalled(const FileExistsFn &exists)
{
    const auto check = exists ? exists : FileExistsFn{ defaultFileExists };
    if (check(QStringLiteral(TESSERA_SNAP_PLUGIN_PATH)))
        return true;
    return check(QString::fromLatin1(kKnownSnapPluginPath));
}

QString InputSettings::applySnapFallback(const QString &ini, const FileExistsFn &exists)
{
    if (tesseraSnapPluginInstalled(exists))
        return ini;

    const QHash<QString, IniValue> values = parseIniValues(ini);
    const QString plugins = values.value(QStringLiteral("core") + QLatin1Char('\x1f')
                                         + QStringLiteral("plugins")).value;
    QStringList tokens = plugins.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const auto isSnap = [](const QString &token) {
        return token.compare(QLatin1String(kSnapPluginName), Qt::CaseInsensitive) == 0;
    };
    if (std::none_of(tokens.cbegin(), tokens.cend(), isSnap))
        return ini;

    // Без tessera-snap Wayfire не загрузит плагин. Старые Super+стрелки из
    // [grid]/[wm-actions] не возвращаем: у этих плагинов нет ignore_views, и
    // Super+Left/Up/Down развернули бы или свернули открытый Пуск Tessera
    // (task#31). Оставляем только безопасные сочетания: половины на цифровой
    // клавиатуре и разворот по Alt+F10.
    tokens.erase(std::remove_if(tokens.begin(), tokens.end(), isSnap), tokens.end());
    QString out = updateWayfireIniSection(ini, QStringLiteral("core"), {
        { QStringLiteral("plugins"), tokens.join(QLatin1Char(' ')) }
    });
    out = updateWayfireIniSection(out, QStringLiteral("grid"), {
        { QStringLiteral("slot_l"), QStringLiteral("<super> KEY_KP4") },
        { QStringLiteral("slot_r"), QStringLiteral("<super> KEY_KP6") },
    });
    out = updateWayfireIniSection(out, QStringLiteral("wm-actions"), {
        { QStringLiteral("toggle_maximize"), QStringLiteral("<alt> KEY_F10") },
        { QStringLiteral("minimize"), QStringLiteral("none") },
    });
    return out;
}

QString InputSettings::applyDecorFallback(const QString &iniIn, const FileExistsFn &exists)
{
    // Оба собственных плагина Wayfire ставятся одним пакетом, поэтому и
    // откат на штатные плагины делаем в одном месте.
    const QString ini = applySnapFallback(iniIn, exists);
    if (tesseraDecorPluginInstalled(exists))
        return ini;

    const QString decorSection = QString::fromLatin1(kDecorPluginName);
    const bool hasSection = iniHasSection(ini, decorSection);
    const QHash<QString, IniValue> values = parseIniValues(ini);
    const QString plugins = values.value(QStringLiteral("core") + QLatin1Char('\x1f')
                                         + QStringLiteral("plugins")).value;
    QStringList tokens = plugins.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const bool hasPlugin = std::any_of(tokens.cbegin(), tokens.cend(), [](const QString &token) {
        return token.compare(QLatin1String(kDecorPluginName), Qt::CaseInsensitive) == 0;
    });
    if (!hasSection && !hasPlugin)
        return ini;

    QString out = ini;
    if (hasPlugin) {
        QStringList replaced;
        for (const QString &token : std::as_const(tokens)) {
            if (token.compare(QLatin1String(kDecorPluginName), Qt::CaseInsensitive) == 0)
                continue;
            replaced.append(token);
        }
        if (!replaced.contains(QString::fromLatin1(kBuiltinDecorPluginName), Qt::CaseInsensitive))
            replaced.append(QString::fromLatin1(kBuiltinDecorPluginName));
        out = updateWayfireIniSection(out, QStringLiteral("core"), {
            { QStringLiteral("plugins"), replaced.join(QLatin1Char(' ')) }
        });
    }

    // [tessera-decor] → [decoration]; сохраняем ignore_views, остальные
    // Tessera-специфичные ключи встроенный плагин просто игнорирует.
    out = renameDecorSectionHeaders(out);
    QString ignoreViews = values.value(decorSection + QLatin1Char('\x1f')
                                       + QStringLiteral("ignore_views")).value;
    if (ignoreViews.isEmpty()) {
        ignoreViews = values.value(QStringLiteral("decoration") + QLatin1Char('\x1f')
                                   + QStringLiteral("ignore_views")).value;
    }
    if (ignoreViews.isEmpty())
        ignoreViews = defaultDecorIgnoreViews();
    out = updateWayfireIniSection(out, QStringLiteral("decoration"), {
        { QStringLiteral("ignore_views"), ignoreViews }
    });
    return out;
}

bool InputSettings::syncWayfireDecorIni(const QString &iniPath, const QColor &accent)
{
    if (!accent.isValid())
        return false;

    QString text;
    bool validUtf8 = true;
    if (!readTextFileChecked(iniPath, &text, &validUtf8) || !validUtf8)
        return false;
    if (wayfireDecorSection(text) != QLatin1String(kDecorPluginName))
        return false;

    const QString accentHex = QStringLiteral("\\#%1ff")
        .arg(accent.name(QColor::HexRgb).mid(1));
    double hue = accent.hslHueF();
    if (hue < 0.0)
        hue = 0.0;
    const double sat = qMin(0.12, accent.hslSaturationF() * 0.18);
    const QColor active = QColor::fromHslF(hue, sat, 0.17, 1.0);
    const QString activeHex = QStringLiteral("\\#%1ff")
        .arg(active.name(QColor::HexRgb).mid(1));

    const QString updated = updateWayfireIniSection(text, QString::fromLatin1(kDecorPluginName), {
        { QStringLiteral("accent_color"), accentHex },
        { QStringLiteral("active_color"), activeHex }
    });
    if (updated == text)
        return true;
    return writeTextFileAtomic(iniPath, updated);
}

void InputSettings::syncWayfireDecor(const QColor &accent)
{
    if (activeCompositor() != QLatin1String("wayfire"))
        return;
    if (!syncWayfireDecorIni(userWayfireIniPath(), accent))
        qWarning() << "tessera: cannot sync [tessera-decor] colours";
}

// Единственный список ключей, которые принадлежат пользователю (их пишет
// updateWayfireIniText). Всё остальное при миграции берётся из системного
// шаблона: plugins, новые [command]-биндинги, [idle] и т. п.
QList<QPair<QString, QString>> InputSettings::managedWayfireKeys()
{
    return {
        { QStringLiteral("input"), QStringLiteral("xkb_layout") },
        { QStringLiteral("input"), QStringLiteral("xkb_options") },
        { QStringLiteral("input"), QStringLiteral("kb_repeat_delay") },
        { QStringLiteral("input"), QStringLiteral("kb_repeat_rate") },
        { QStringLiteral("input"), QStringLiteral("tap_to_click") },
        { QStringLiteral("input"), QStringLiteral("mouse_cursor_speed") },
        { QStringLiteral("input"), QStringLiteral("mouse_natural_scroll") },
        { QStringLiteral("input"), QStringLiteral("touchpad_cursor_speed") },
        { QStringLiteral("input"), QStringLiteral("natural_scroll") },
        { QStringLiteral("input"), QStringLiteral("cursor_theme") },
        { QStringLiteral("input"), QStringLiteral("cursor_size") },
        { QStringLiteral("decoration"), QStringLiteral("ignore_views") },
        { QStringLiteral("tessera-decor"), QStringLiteral("ignore_views") },
        { QStringLiteral("animate"), QStringLiteral("open_animation") },
        { QStringLiteral("animate"), QStringLiteral("close_animation") },
        { QStringLiteral("animate"), QStringLiteral("minimize_animation") },
        { QStringLiteral("command"), QStringLiteral("binding_layout_next") },
        { QStringLiteral("command"), QStringLiteral("command_layout_next") },
    };
}

QString InputSettings::rebaseWayfireIni(const QString &userIni, const QString &systemIni,
                                        const FileExistsFn &exists)
{
    // Собираем последние значения ключей из старого файла
    // (Wayfire читает последнюю секцию/ключ, поэтому побеждает последнее значение).
    QStringList userOrder;
    QHash<QString, IniValue> userValues = parseIniValues(userIni, &userOrder);
    const QHash<QString, IniValue> systemValues = parseIniValues(systemIni);
    QSet<QString> systemKeys;
    systemKeys.reserve(systemValues.size());
    for (auto it = systemValues.cbegin(); it != systemValues.cend(); ++it)
        systemKeys.insert(it.key());

    const auto valueOf = [&userValues](const QString &section, const QString &key) {
        return userValues.value(section + QLatin1Char('\x1f') + key.toLower()).value;
    };
    const auto setValue = [&userValues](const QString &section, const QString &key,
                                        const QString &value) {
        userValues.insert(section + QLatin1Char('\x1f') + key.toLower(),
                          IniValue{ section, section, key, value });
    };

    // Раскладка: файлы до версии 3 могли держать grp:win_space_toggle в xkb_options.
    // Теперь Super+Space — это биндинг [command] (IPC), и вместе с XKB-опцией
    // раскладка переключалась бы дважды. Пересобираем пару ключей из выбранного
    // пользователем сочетания так же, как это делает InputSettings при записи.
    const QString xkbKey = QStringLiteral("input") + QLatin1Char('\x1f') + QStringLiteral("xkb_options");
    if (userValues.contains(xkbKey)) {
        const QString oldOptions = valueOf(QStringLiteral("input"), QStringLiteral("xkb_options"));
        const QString shortcutId = shortcutFromGrpOptions(oldOptions);
        QStringList kept;
        for (const QString &part : oldOptions.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString p = part.trimmed();
            if (!p.isEmpty() && !p.startsWith(QLatin1String("grp:"))) kept.append(p);
        }
        const QString grp = wayfireXkbGrpOptions(shortcutId);
        if (!grp.isEmpty()) kept.append(grp);
        setValue(QStringLiteral("input"), QStringLiteral("xkb_options"), kept.join(QLatin1Char(',')));
        setValue(QStringLiteral("command"), QStringLiteral("binding_layout_next"),
                 shortcutUsesWinSpace(shortcutId) ? QStringLiteral("<super> KEY_SPACE")
                                                  : QStringLiteral("none"));
    }

    // Управляемые ключи берём у пользователя. Всё остальное — из нового шаблона.
    const auto managed = managedWayfireKeys();
    QSet<QString> managedKeys;
    QMap<QString, QList<QPair<QString, QString>>> updatesBySection;
    for (const auto &entry : managed) {
        const QString sectionLower = entry.first.toLower();
        const QString fullKey = sectionLower + QLatin1Char('\x1f') + entry.second.toLower();
        managedKeys.insert(fullKey);
        if (userValues.contains(fullKey)) {
            updatesBySection[sectionLower].append(
                { entry.second, userValues.value(fullKey).value });
        }
    }

    // Новый шаблон использует [tessera-decor]; старые файлы хранили
    // ignore_views в [decoration]. Переносим значение в новую секцию.
    const bool usesTesseraDecor =
        wayfireDecorSection(systemIni) == QLatin1String(kDecorPluginName);
    if (usesTesseraDecor) {
        const QString tesseraKey = QStringLiteral("tessera-decor") + QLatin1Char('\x1f')
            + QStringLiteral("ignore_views");
        const QString oldKey = QStringLiteral("decoration") + QLatin1Char('\x1f')
            + QStringLiteral("ignore_views");
        if (!userValues.contains(tesseraKey) && userValues.contains(oldKey)) {
            updatesBySection[QStringLiteral("tessera-decor")].append(
                { QStringLiteral("ignore_views"), userValues.value(oldKey).value });
        }
        updatesBySection.remove(QStringLiteral("decoration"));
    }

    QString out = systemIni;
    for (auto it = updatesBySection.cbegin(); it != updatesBySection.cend(); ++it)
        out = updateWayfireIniSection(out, it.key(), it.value());

    // Особый случай [core] plugins: новый набор плагинов объединяем с теми,
    // которые пользователь добавил сам, чтобы сторонние плагины не пропали.
    const QString pluginsKey = QStringLiteral("core") + QLatin1Char('\x1f') + QStringLiteral("plugins");
    QStringList plugins = systemValues.value(pluginsKey).value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const QStringList userPlugins = userValues.value(pluginsKey).value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const bool templateUsesTesseraDecor =
        wayfireDecorSection(systemIni) == QLatin1String(kDecorPluginName);
    for (const QString &plugin : userPlugins) {
        // Два плагина декораций одновременно конфликтуют: оставляем только
        // тот, который выбран новым шаблоном.
        if (templateUsesTesseraDecor
            && plugin.compare(QLatin1String(kBuiltinDecorPluginName), Qt::CaseInsensitive) == 0)
            continue;
        if (!templateUsesTesseraDecor
            && plugin.compare(QLatin1String(kDecorPluginName), Qt::CaseInsensitive) == 0)
            continue;
        if (!plugins.contains(plugin, Qt::CaseInsensitive)) plugins.append(plugin);
    }
    if (!plugins.isEmpty() || userValues.contains(pluginsKey)) {
        out = updateWayfireIniSection(out, QStringLiteral("core"), {
            { QStringLiteral("plugins"), plugins.join(QLatin1Char(' ')) }
        });
    }

    // Реализация [animate] выводится из выбранного пользователем режима, а не
    // копируется из старого файла: иначе новые matcher/duration не применялись бы.
    const QString animationMode = parseWayfireIniText(userIni).windowAnimations;
    out = updateWayfireIniSection(out, QStringLiteral("animate"),
                                  wayfireAnimationUpdates(animationMode));

    // Всё, чего нет в новом шаблоне, считаем пользовательским: незнакомые
    // секции, дополнительные биндинги [command], записи [autostart] и т. п.
    // Ключи, которые есть в шаблоне, остаются шаблонными (кроме управляемых).
    const QSet<QString> implementationAnimateKeys = {
        QStringLiteral("enabled_for"),
        QStringLiteral("duration"),
        QStringLiteral("fade_enabled_for"),
        QStringLiteral("fade_duration"),
        QStringLiteral("zoom_enabled_for"),
        QStringLiteral("zoom_duration"),
        QStringLiteral("fire_enabled_for"),
    };
    QMap<QString, QList<QPair<QString, QString>>> carries;
    for (const QString &fullKey : std::as_const(userOrder)) {
        if (systemKeys.contains(fullKey) || managedKeys.contains(fullKey)
            || fullKey == pluginsKey)
            continue;
        const IniValue value = userValues.value(fullKey);
        if (value.section.isEmpty() || value.key.isEmpty()) continue;
        if (usesTesseraDecor && value.section == QLatin1String("decoration"))
            continue;
        if (value.section == QLatin1String("animate")
            && implementationAnimateKeys.contains(value.key.toLower()))
            continue;
        const QString sectionName = value.sectionOriginal.isEmpty()
            ? value.section : value.sectionOriginal;
        carries[sectionName].append({ value.key, value.value });
    }
    for (auto it = carries.cbegin(); it != carries.cend(); ++it)
        out = updateWayfireIniSection(out, it.key(), it.value());

    // Диагностика: какие ключи остались шаблонными (пользователь их не задавал
    // или это управляемые ключи, которых у него не было).
    QStringList fromTemplate;
    for (const QString &fullKey : systemKeys) {
        if (managedKeys.contains(fullKey) && userValues.contains(fullKey)) continue;
        fromTemplate.append(QString(fullKey).replace(QLatin1Char('\x1f'), QLatin1Char('/')));
    }
    fromTemplate.sort();
    qInfo().noquote() << "tessera: wayfire.ini migration: keys taken from template:"
                      << fromTemplate.join(QStringLiteral(", "));
    return applyDecorFallback(out, exists);
}

InputSettings::WayfireMigrationResult InputSettings::migrateUserWayfireIni(
    const QString &userIniPath, const QString &systemIniPath, const FileExistsFn &exists)
{
    WayfireMigrationResult result;

    QString systemText;
    bool systemUtf8 = true;
    if (!readTextFileChecked(systemIniPath, &systemText, &systemUtf8)) {
        result.error = QStringLiteral("system Wayfire config not found: %1").arg(systemIniPath);
        qWarning() << "tessera:" << result.error;
        return result;
    }
    if (!systemUtf8 || !wayfireIniUsable(systemText)) {
        result.error = QStringLiteral("system Wayfire config is unusable: %1").arg(systemIniPath);
        qWarning() << "tessera:" << result.error;
        return result;
    }
    result.newVersion = wayfireConfigVersion(systemText);

    QFileInfo fi(userIniPath);
    const bool userExists = QFileInfo::exists(userIniPath);
    if (!userExists) {
        if (!fi.dir().mkpath(QStringLiteral("."))) {
            result.error = QStringLiteral("cannot create directory %1").arg(fi.dir().absolutePath());
            qWarning() << "tessera:" << result.error;
            return result;
        }
        QString error;
        if (!writeTextFileAtomic(userIniPath, applyDecorFallback(systemText, exists), &error)) {
            result.error = error;
            qWarning() << "tessera: cannot seed Wayfire config:" << error;
            return result;
        }
        result.action = WayfireMigrationAction::Seeded;
        return result;
    }

    QString userText;
    bool userUtf8 = true;
    if (!readTextFileChecked(userIniPath, &userText, &userUtf8)) {
        result.error = QStringLiteral("cannot read user Wayfire config: %1").arg(userIniPath);
        qWarning() << "tessera:" << result.error;
        return result;
    }
    if (!userUtf8) {
        // Не переписываем файл, который не сможем прочитать без потерь.
        result.error = QStringLiteral("user Wayfire config is not valid UTF-8: %1").arg(userIniPath);
        qWarning() << "tessera: refusing to rewrite invalid UTF-8 Wayfire config" << userIniPath;
        return result;
    }
    result.oldVersion = wayfireConfigVersion(userText);

    if (!fi.dir().mkpath(QStringLiteral("."))) {
        result.error = QStringLiteral("cannot create directory %1").arg(fi.dir().absolutePath());
        qWarning() << "tessera:" << result.error;
        return result;
    }

    // Нерабочий файл (нет [core]/plugins или [autostart]) не мигрируем:
    // сохраняем как .broken и берём целый системный шаблон.
    if (!wayfireIniUsable(userText)) {
        const QString brokenBackup = userIniPath + QStringLiteral(".broken");
        QString error;
        if (!writeTextFileAtomic(brokenBackup, userText, &error)) {
            result.error = error;
            qWarning() << "tessera: cannot back up broken Wayfire config:" << error;
            return result;
        }
        if (!writeTextFileAtomic(userIniPath, applyDecorFallback(systemText, exists), &error)) {
            result.error = error;
            qWarning() << "tessera: cannot repair Wayfire config:" << error;
            return result;
        }
        result.action = WayfireMigrationAction::Repaired;
        result.backupPath = brokenBackup;
        return result;
    }

    if (result.oldVersion >= result.newVersion) {
        // Файл не старше шаблона (в том числе новее после отката пакета) — не трогаем.
        // Исключение: плагина tessera-decor нет в системе, а файл на него ссылается.
        const QString fallback = applyDecorFallback(userText, exists);
        if (fallback == userText) {
            result.action = WayfireMigrationAction::Unchanged;
            return result;
        }
        const QString backup = userIniPath + QStringLiteral(".bak-")
            + QString::number(result.oldVersion);
        QString error;
        if (!writeTextFileAtomic(backup, userText, &error)
            || !writeTextFileAtomic(userIniPath, fallback, &error)) {
            result.error = error;
            qWarning() << "tessera: cannot apply decoration fallback:" << error;
            return result;
        }
        result.action = WayfireMigrationAction::Migrated;
        result.backupPath = backup;
        return result;
    }

    const QString migrated = rebaseWayfireIni(userText, systemText, exists);
    if (!wayfireIniUsable(migrated)) {
        result.error = QStringLiteral("migrated Wayfire config lost [core]/plugins or [autostart]");
        qWarning() << "tessera:" << result.error;
        return result;
    }

    // Сначала сохраняем старый файл, затем атомарно заменяем его новым.
    const QString backup = userIniPath + QStringLiteral(".bak-")
        + QString::number(result.oldVersion);
    QString error;
    if (!writeTextFileAtomic(backup, userText, &error)) {
        result.error = error;
        qWarning() << "tessera: cannot back up Wayfire config:" << error;
        return result;
    }
    if (!writeTextFileAtomic(userIniPath, migrated, &error)) {
        result.error = error;
        qWarning() << "tessera: cannot write migrated Wayfire config:" << error;
        return result;
    }

    result.action = WayfireMigrationAction::Migrated;
    result.backupPath = backup;
    return result;
}

bool InputSettings::ensureUserWayfireIni(const QString &userIniPath, const QString &systemIniPath)
{
    return migrateUserWayfireIni(userIniPath, systemIniPath).ok();
}

void InputSettings::reload()
{
    const QString compText = readTextFile(userCompositorFile()).trimmed().toLower();
    if (compText.startsWith(QLatin1String("labwc")))
        m_preferredCompositor = QStringLiteral("labwc");
    else
        m_preferredCompositor = QStringLiteral("wayfire");

    const QString ud = userConfigDir();
    const QString sd = systemConfigDir();

    if (activeCompositor() == QLatin1String("wayfire")) {
        const QString uWf = userWayfireIniPath();
        const QString sWf = systemWayfireIniPath();
        QString iniText;
        bool validUtf8 = true;
        const bool userRead = readTextFileChecked(uWf, &iniText, &validUtf8);
        if (!userRead || !validUtf8 || !wayfireIniUsable(iniText)) {
            // Пользовательский файл пуст, обрезан или без [autostart] —
            // сеанс всё равно запустится с системного шаблона.
            QString systemText;
            bool systemUtf8 = true;
            if (readTextFileChecked(sWf, &systemText, &systemUtf8) && systemUtf8)
                iniText = systemText;
            else
                iniText.clear();
        }
        if (!iniText.trimmed().isEmpty()) {
            const WayfireConfig wf = parseWayfireIniText(iniText);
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
        migrateUserRcXml(ud, sd);
    }

    const QString userEnv = ud + QStringLiteral("/environment");
    const QString sysEnv = sd + QStringLiteral("/environment");
    const QString envText = QFileInfo::exists(userEnv) ? readTextFile(userEnv) : readTextFile(sysEnv);
    const EnvConfig ec = parseEnvironmentText(envText);

    const QString userRc = ud + QStringLiteral("/rc.xml");
    const QString sysRc = sd + QStringLiteral("/rc.xml");
    const QString rcText = QFileInfo::exists(userRc) ? readTextFile(userRc) : readTextFile(sysRc);
    const RcConfig rc = parseRcXmlText(rcText);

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
    if (!writeTextFileAtomic(userCompositorFile(), clean + QLatin1Char('\n')))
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
        const QString uWf = userWayfireIniPath();
        if (!ensureUserWayfireIni(uWf, systemWayfireIniPath())) {
            qWarning() << "tessera: cannot prepare Wayfire config, settings were not saved:" << uWf;
            return;
        }

        QString iniText;
        bool validUtf8 = true;
        if (!readTextFileChecked(uWf, &iniText, &validUtf8)) {
            qWarning() << "tessera: cannot read Wayfire config:" << uWf;
            return;
        }
        if (!validUtf8) {
            qWarning() << "tessera: refusing to rewrite Wayfire config with invalid UTF-8:" << uWf;
            return;
        }

        const QString updatedIni = updateWayfireIniText(
            iniText,
            m_layouts, m_toggleShortcut,
            m_repeatDelay, m_repeatRate,
            m_pointerSpeed, m_naturalScroll, m_tapToClick,
            m_windowDecorations, m_cursorTheme, m_cursorSize,
            m_windowAnimations, m_pointerDevice);
        QString error;
        if (!writeTextFileAtomic(uWf, updatedIni, &error))
            qWarning() << "tessera: cannot save Wayfire config:" << error;
        return;
    }

    const QString ud = userConfigDir();
    if (!ensureUserConfigDir(ud, systemConfigDir())) {
        qWarning() << "tessera: cannot prepare labwc config directory:" << ud;
        return;
    }

    const QString envPath = ud + QStringLiteral("/environment");
    QString envText;
    bool envUtf8 = true;
    if (!readTextFileChecked(envPath, &envText, &envUtf8)) {
        qWarning() << "tessera: cannot read labwc environment:" << envPath;
        return;
    }
    if (!envUtf8) {
        qWarning() << "tessera: refusing to rewrite invalid UTF-8 labwc environment:" << envPath;
        return;
    }
    const QString updatedEnv = updateEnvironmentText(envText, m_layouts, m_toggleShortcut,
                                                     m_cursorTheme, m_cursorSize);
    if (!writeTextFileAtomic(envPath, updatedEnv))
        qWarning() << "tessera: cannot save labwc environment:" << envPath;

    const QString rcPath = ud + QStringLiteral("/rc.xml");
    QString rcText;
    bool rcUtf8 = true;
    if (!readTextFileChecked(rcPath, &rcText, &rcUtf8)) {
        qWarning() << "tessera: cannot read labwc rc.xml:" << rcPath;
        return;
    }
    if (!rcUtf8) {
        qWarning() << "tessera: refusing to rewrite invalid UTF-8 labwc rc.xml:" << rcPath;
        return;
    }
    const QString sysRcText = readTextFile(systemConfigDir() + QStringLiteral("/rc.xml"));
    QString updatedRc = updateRcXmlText(rcText,
                                        m_repeatDelay, m_repeatRate,
                                        m_pointerSpeed, m_naturalScroll, m_tapToClick,
                                        m_windowDecorations);
    updatedRc = migrateMissingKeybinds(updatedRc, sysRcText);
    updatedRc = migrateMissingSections(updatedRc, sysRcText);
    if (!writeTextFileAtomic(rcPath, updatedRc))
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
