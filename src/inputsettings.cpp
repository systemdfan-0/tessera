#include "inputsettings.h"
#include "toplevels.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <qguiapplication_platform.h>
#include <unistd.h>
#include <wayland-client.h>

#include "qwayland-virtual-keyboard-unstable-v1.h"

namespace {

QString readTextFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(f.readAll());
}

bool writeTextFile(const QString &path, const QString &content)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    f.write(content.toUtf8());
    return f.commit();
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
    if (qGuiApp && QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive)) {
        m_vkbManager = new VirtualKeyboardManager;
        ensureWaylandKeyboard();
        connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow *) {
            ensureWaylandKeyboard();
        });
    }
}

InputSettings::~InputSettings()
{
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

QString InputSettings::currentLayoutCode() const
{
    if (m_layouts.isEmpty()) return QStringLiteral("EN");
    const int idx = qBound(0, m_currentLayoutIndex, m_layouts.size() - 1);
    return layoutShortLabel(m_layouts.at(idx));
}

QString InputSettings::layoutShortLabel(const QString &code)
{
    const QString c = code.trimmed().toLower();
    if (c == QLatin1String("us") || c == QLatin1String("gb") || c == QLatin1String("en"))
        return QStringLiteral("EN");
    if (c == QLatin1String("ua"))
        return QStringLiteral("UK");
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

void InputSettings::reload()
{
    const QString ud = userConfigDir();
    const QString sd = systemConfigDir();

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
    emit changed();
    scheduleSave();
}

void InputSettings::setNaturalScroll(bool on)
{
    if (on == m_naturalScroll) return;
    m_naturalScroll = on;
    emit changed();
    scheduleSave();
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

void InputSettings::nextLayout()
{
    ensureWaylandKeyboard();
    if (m_layouts.size() <= 1) return;
    const int nextIdx = (m_currentLayoutIndex + 1) % m_layouts.size();
    m_currentLayoutIndex = nextIdx;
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
    const QString ud = userConfigDir();
    if (!ensureUserConfigDir(ud, systemConfigDir())) return;

    const QString envPath = ud + QStringLiteral("/environment");
    const QString updatedEnv = updateEnvironmentText(readTextFile(envPath), m_layouts, m_toggleShortcut,
                                                     m_cursorTheme, m_cursorSize);
    writeTextFile(envPath, updatedEnv);

    const QString rcPath = ud + QStringLiteral("/rc.xml");
    const QString sysRcText = readTextFile(systemConfigDir() + QStringLiteral("/rc.xml"));
    QString updatedRc = updateRcXmlText(readTextFile(rcPath),
                                        m_repeatDelay, m_repeatRate,
                                        m_pointerSpeed, m_naturalScroll, m_tapToClick,
                                        m_windowDecorations);
    updatedRc = migrateMissingKeybinds(updatedRc, sysRcText);
    updatedRc = migrateMissingSections(updatedRc, sysRcText);
    writeTextFile(rcPath, updatedRc);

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
    if (m_layouts.isEmpty()) return;
    const int idx = static_cast<int>(group) % m_layouts.size();
    if (idx != m_currentLayoutIndex) {
        m_currentLayoutIndex = idx;
        emit layoutChanged();
    }
}

void InputSettings::resetVirtualKeyboard()
{
    delete m_vkbDevice;
    m_vkbDevice = nullptr;
    m_vkbKeymapSent = false;
}
