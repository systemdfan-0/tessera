#include "wayfireconfig.h"

#include "inifile.h"
#include "keyboardlayouts.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <utility>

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

// Общие значения [animate] для выбранного пользователем режима. Используется
// и при сохранении настроек (updateIniText), и при миграции старого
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

} // namespace

namespace WayfireConfig {

QString userConfigDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/tessera/labwc");
}

QString systemConfigDir()
{
    const QString env = qEnvironmentVariable("TESSERA_SYSTEM_LABWC_DIR");
    return env.isEmpty() ? QStringLiteral("/usr/share/tessera-shell/labwc") : env;
}

QString userIniPath()
{
    // tessera-session запускает Wayfire с -c на пользовательском файле и экспортирует
    // WAYFIRE_CONFIG_FILE. Пишем именно туда, чтобы изменения применялись без перелогина.
    const QString env = qEnvironmentVariable("WAYFIRE_CONFIG_FILE");
    if (!env.trimmed().isEmpty()) return env;
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/tessera/wayfire.ini");
}

QString systemIniPath()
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

Config parseIniText(const QString &ini)
{
    Config cfg;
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
        if (QString parsedSection; IniFile::parseHeaderLine(line, &parsedSection)) {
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
                cfg.env.toggleShortcut = KeyboardLayouts::shortcutFromGrpOptions(val);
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
                cfg.touchpadNaturalScroll = IniFile::parseBool(val, cfg.touchpadNaturalScroll);
                cfg.hasTouchpadNaturalScroll = true;
            } else if (key == QLatin1String("mouse_natural_scroll")) {
                cfg.mouseNaturalScroll = IniFile::parseBool(val, cfg.mouseNaturalScroll);
                cfg.hasMouseNaturalScroll = true;
            } else if (key == QLatin1String("tap_to_click")) {
                cfg.rc.tapToClick = IniFile::parseBool(val, cfg.rc.tapToClick);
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


QString updateIniText(const QString &existingIni,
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
        if (QString parsedSection; IniFile::parseHeaderLine(t, &parsedSection)) {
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
    const QString grpStr = KeyboardLayouts::wayfireXkbGrpOptions(shortcutId);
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

    QString out = IniFile::updateSection(existingIni, QStringLiteral("input"), inputUpdates);

    const QString tesseraApp = QStringLiteral("io.github.systemdfan.Tessera");
    const QString normalViews = QStringLiteral(
        "(type equals \"toplevel\" & !(app_id equals \"%1\")) | (type equals \"x-or\" & focusable equals true)")
        .arg(tesseraApp);
    const QString ignoreViews = windowDecorations
        ? QStringLiteral("app_id equals \"%1\"").arg(tesseraApp)
        : QStringLiteral("all");
    out = IniFile::updateSection(out, decorSection(existingIni), {
        { QStringLiteral("ignore_views"), ignoreViews }
    });

    // Wayfire animate.cpp оставляет desired_effect_name пустым, если ни один matcher
    // не совпал, и пишет "Unknown animation type: \"\"". Поэтому для окон, которые
    // намеренно исключены из обычных анимаций (Tessera, layer-shell), задаём
    // zoom-фолбэк длительностью 0 мс: эффект не виден, но лог чистый.
    out = IniFile::updateSection(out, QStringLiteral("animate"),
                                  wayfireAnimationUpdates(windowAnimations));

    // Super+Space: не XKB-опция, а биндинг Wayfire, который через IPC меняет
    // раскладку. Так одиночный <super> (Пуск) не срабатывает на combos.
    const bool wantsWinSpace = KeyboardLayouts::shortcutUsesWinSpace(shortcutId);
    out = IniFile::updateSection(out, QStringLiteral("command"), {
        { QStringLiteral("binding_layout_next"),
          wantsWinSpace ? QStringLiteral("<super> KEY_SPACE") : QStringLiteral("none") },
        { QStringLiteral("command_layout_next"), QStringLiteral("tessera-shell layout-next") }
    });
    return out;
}

bool iniUsable(const QString &ini)
{
    if (ini.trimmed().isEmpty()) return false;
    QString section;
    bool hasAutostart = false;
    bool hasCore = false;
    bool hasPlugins = false;
    for (const QString &raw : ini.split('\n')) {
        const QString line = raw.trimmed();
        if (QString parsed; IniFile::parseHeaderLine(line, &parsed)) {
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

int configVersion(const QString &ini)
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*#\\s*tessera-config-version\\s*=\\s*(\\d+)"));
    for (const QString &raw : ini.split(QLatin1Char('\n'))) {
        const auto m = re.match(IniFile::stripLineEnding(raw));
        if (!m.hasMatch()) continue;
        bool ok = false;
        const int version = m.captured(1).toInt(&ok);
        return ok ? version : 0;
    }
    return 0; // файл без маркера — самая старая версия
}

bool decorPluginInstalled(const FileExistsFn &exists)
{
    const auto check = exists ? exists : FileExistsFn{ defaultFileExists };
    if (check(QStringLiteral(TESSERA_DECOR_PLUGIN_PATH)))
        return true;
    return check(QString::fromLatin1(kKnownDecorPluginPath));
}

QString decorSection(const QString &ini)
{
    const QHash<QString, IniFile::Value> values = IniFile::parseValues(ini);
    const QString plugins = values.value(QStringLiteral("core") + QLatin1Char('\x1f')
                                         + QStringLiteral("plugins")).value;
    const QStringList tokens = plugins.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &token : tokens) {
        if (token.compare(QLatin1String(kDecorPluginName), Qt::CaseInsensitive) == 0)
            return QString::fromLatin1(kDecorPluginName);
    }
    // Плагин ещё не в plugins, но секция уже есть (например, после ручной правки).
    if (IniFile::hasSection(ini, QString::fromLatin1(kDecorPluginName)))
        return QString::fromLatin1(kDecorPluginName);
    return QString::fromLatin1(kBuiltinDecorPluginName);
}

bool snapPluginInstalled(const FileExistsFn &exists)
{
    const auto check = exists ? exists : FileExistsFn{ defaultFileExists };
    if (check(QStringLiteral(TESSERA_SNAP_PLUGIN_PATH)))
        return true;
    return check(QString::fromLatin1(kKnownSnapPluginPath));
}

QString applySnapFallback(const QString &ini, const FileExistsFn &exists)
{
    if (snapPluginInstalled(exists))
        return ini;

    const QHash<QString, IniFile::Value> values = IniFile::parseValues(ini);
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
    QString out = IniFile::updateSection(ini, QStringLiteral("core"), {
        { QStringLiteral("plugins"), tokens.join(QLatin1Char(' ')) }
    });
    out = IniFile::updateSection(out, QStringLiteral("grid"), {
        { QStringLiteral("slot_l"), QStringLiteral("<super> KEY_KP4") },
        { QStringLiteral("slot_r"), QStringLiteral("<super> KEY_KP6") },
    });
    out = IniFile::updateSection(out, QStringLiteral("wm-actions"), {
        { QStringLiteral("toggle_maximize"), QStringLiteral("<alt> KEY_F10") },
        { QStringLiteral("minimize"), QStringLiteral("none") },
    });
    return out;
}

QString applyDecorFallback(const QString &iniIn, const FileExistsFn &exists)
{
    // Оба собственных плагина Wayfire ставятся одним пакетом, поэтому и
    // откат на штатные плагины делаем в одном месте.
    const QString ini = applySnapFallback(iniIn, exists);
    if (decorPluginInstalled(exists))
        return ini;

    const QString decorSection = QString::fromLatin1(kDecorPluginName);
    const bool hasSection = IniFile::hasSection(ini, decorSection);
    const QHash<QString, IniFile::Value> values = IniFile::parseValues(ini);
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
        out = IniFile::updateSection(out, QStringLiteral("core"), {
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
    out = IniFile::updateSection(out, QStringLiteral("decoration"), {
        { QStringLiteral("ignore_views"), ignoreViews }
    });
    return out;
}

bool syncDecorIni(const QString &iniPath, const QColor &accent)
{
    if (!accent.isValid())
        return false;

    QString text;
    bool validUtf8 = true;
    if (!IniFile::readTextChecked(iniPath, &text, &validUtf8) || !validUtf8)
        return false;
    if (decorSection(text) != QLatin1String(kDecorPluginName))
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

    const QString updated = IniFile::updateSection(text, QString::fromLatin1(kDecorPluginName), {
        { QStringLiteral("accent_color"), accentHex },
        { QStringLiteral("active_color"), activeHex }
    });
    if (updated == text)
        return true;
    return IniFile::writeAtomic(iniPath, updated);
}


QList<QPair<QString, QString>> managedKeys()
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

QString rebaseIni(const QString &userIni, const QString &systemIni,
                                        const FileExistsFn &exists)
{
    // Собираем последние значения ключей из старого файла
    // (Wayfire читает последнюю секцию/ключ, поэтому побеждает последнее значение).
    QStringList userOrder;
    QHash<QString, IniFile::Value> userValues = IniFile::parseValues(userIni, &userOrder);
    const QHash<QString, IniFile::Value> systemValues = IniFile::parseValues(systemIni);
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
                          IniFile::Value{ section, section, key, value });
    };

    // Раскладка: файлы до версии 3 могли держать grp:win_space_toggle в xkb_options.
    // Теперь Super+Space — это биндинг [command] (IPC), и вместе с XKB-опцией
    // раскладка переключалась бы дважды. Пересобираем пару ключей из выбранного
    // пользователем сочетания так же, как это делает InputSettings при записи.
    const QString xkbKey = QStringLiteral("input") + QLatin1Char('\x1f') + QStringLiteral("xkb_options");
    if (userValues.contains(xkbKey)) {
        const QString oldOptions = valueOf(QStringLiteral("input"), QStringLiteral("xkb_options"));
        const QString shortcutId = KeyboardLayouts::shortcutFromGrpOptions(oldOptions);
        QStringList kept;
        for (const QString &part : oldOptions.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString p = part.trimmed();
            if (!p.isEmpty() && !p.startsWith(QLatin1String("grp:"))) kept.append(p);
        }
        const QString grp = KeyboardLayouts::wayfireXkbGrpOptions(shortcutId);
        if (!grp.isEmpty()) kept.append(grp);
        setValue(QStringLiteral("input"), QStringLiteral("xkb_options"), kept.join(QLatin1Char(',')));
        setValue(QStringLiteral("command"), QStringLiteral("binding_layout_next"),
                 KeyboardLayouts::shortcutUsesWinSpace(shortcutId) ? QStringLiteral("<super> KEY_SPACE")
                                                  : QStringLiteral("none"));
    }

    // Управляемые ключи берём у пользователя. Всё остальное — из нового шаблона.
    const auto managed = managedKeys();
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
        decorSection(systemIni) == QLatin1String(kDecorPluginName);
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
        out = IniFile::updateSection(out, it.key(), it.value());

    // Особый случай [core] plugins: новый набор плагинов объединяем с теми,
    // которые пользователь добавил сам, чтобы сторонние плагины не пропали.
    const QString pluginsKey = QStringLiteral("core") + QLatin1Char('\x1f') + QStringLiteral("plugins");
    QStringList plugins = systemValues.value(pluginsKey).value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const QStringList userPlugins = userValues.value(pluginsKey).value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const bool templateUsesTesseraDecor =
        decorSection(systemIni) == QLatin1String(kDecorPluginName);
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
        out = IniFile::updateSection(out, QStringLiteral("core"), {
            { QStringLiteral("plugins"), plugins.join(QLatin1Char(' ')) }
        });
    }

    // Реализация [animate] выводится из выбранного пользователем режима, а не
    // копируется из старого файла: иначе новые matcher/duration не применялись бы.
    const QString animationMode = parseIniText(userIni).windowAnimations;
    out = IniFile::updateSection(out, QStringLiteral("animate"),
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
        const IniFile::Value value = userValues.value(fullKey);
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
        out = IniFile::updateSection(out, it.key(), it.value());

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

MigrationResult migrateUserIni(
    const QString &userIniPath, const QString &systemIniPath, const FileExistsFn &exists)
{
    MigrationResult result;

    QString systemText;
    bool systemUtf8 = true;
    if (!IniFile::readTextChecked(systemIniPath, &systemText, &systemUtf8)) {
        result.error = QStringLiteral("system Wayfire config not found: %1").arg(systemIniPath);
        qWarning() << "tessera:" << result.error;
        return result;
    }
    if (!systemUtf8 || !iniUsable(systemText)) {
        result.error = QStringLiteral("system Wayfire config is unusable: %1").arg(systemIniPath);
        qWarning() << "tessera:" << result.error;
        return result;
    }
    result.newVersion = configVersion(systemText);

    QFileInfo fi(userIniPath);
    const bool userExists = QFileInfo::exists(userIniPath);
    if (!userExists) {
        if (!fi.dir().mkpath(QStringLiteral("."))) {
            result.error = QStringLiteral("cannot create directory %1").arg(fi.dir().absolutePath());
            qWarning() << "tessera:" << result.error;
            return result;
        }
        QString error;
        if (!IniFile::writeAtomic(userIniPath, applyDecorFallback(systemText, exists), &error)) {
            result.error = error;
            qWarning() << "tessera: cannot seed Wayfire config:" << error;
            return result;
        }
        result.action = MigrationAction::Seeded;
        return result;
    }

    QString userText;
    bool userUtf8 = true;
    if (!IniFile::readTextChecked(userIniPath, &userText, &userUtf8)) {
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
    result.oldVersion = configVersion(userText);

    if (!fi.dir().mkpath(QStringLiteral("."))) {
        result.error = QStringLiteral("cannot create directory %1").arg(fi.dir().absolutePath());
        qWarning() << "tessera:" << result.error;
        return result;
    }

    // Нерабочий файл (нет [core]/plugins или [autostart]) не мигрируем:
    // сохраняем как .broken и берём целый системный шаблон.
    if (!iniUsable(userText)) {
        const QString brokenBackup = userIniPath + QStringLiteral(".broken");
        QString error;
        if (!IniFile::writeAtomic(brokenBackup, userText, &error)) {
            result.error = error;
            qWarning() << "tessera: cannot back up broken Wayfire config:" << error;
            return result;
        }
        if (!IniFile::writeAtomic(userIniPath, applyDecorFallback(systemText, exists), &error)) {
            result.error = error;
            qWarning() << "tessera: cannot repair Wayfire config:" << error;
            return result;
        }
        result.action = MigrationAction::Repaired;
        result.backupPath = brokenBackup;
        return result;
    }

    if (result.oldVersion >= result.newVersion) {
        // Файл не старше шаблона (в том числе новее после отката пакета) — не трогаем.
        // Исключение: плагина tessera-decor нет в системе, а файл на него ссылается.
        const QString fallback = applyDecorFallback(userText, exists);
        if (fallback == userText) {
            result.action = MigrationAction::Unchanged;
            return result;
        }
        const QString backup = userIniPath + QStringLiteral(".bak-")
            + QString::number(result.oldVersion);
        QString error;
        if (!IniFile::writeAtomic(backup, userText, &error)
            || !IniFile::writeAtomic(userIniPath, fallback, &error)) {
            result.error = error;
            qWarning() << "tessera: cannot apply decoration fallback:" << error;
            return result;
        }
        result.action = MigrationAction::Migrated;
        result.backupPath = backup;
        return result;
    }

    const QString migrated = rebaseIni(userText, systemText, exists);
    if (!iniUsable(migrated)) {
        result.error = QStringLiteral("migrated Wayfire config lost [core]/plugins or [autostart]");
        qWarning() << "tessera:" << result.error;
        return result;
    }

    // Сначала сохраняем старый файл, затем атомарно заменяем его новым.
    const QString backup = userIniPath + QStringLiteral(".bak-")
        + QString::number(result.oldVersion);
    QString error;
    if (!IniFile::writeAtomic(backup, userText, &error)) {
        result.error = error;
        qWarning() << "tessera: cannot back up Wayfire config:" << error;
        return result;
    }
    if (!IniFile::writeAtomic(userIniPath, migrated, &error)) {
        result.error = error;
        qWarning() << "tessera: cannot write migrated Wayfire config:" << error;
        return result;
    }

    result.action = MigrationAction::Migrated;
    result.backupPath = backup;
    return result;
}

bool ensureUserIni(const QString &userIniPath, const QString &systemIniPath)
{
    return migrateUserIni(userIniPath, systemIniPath).ok();
}

} // namespace WayfireConfig
