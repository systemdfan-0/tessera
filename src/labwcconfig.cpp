#include "labwcconfig.h"

#include "inifile.h"
#include "keyboardlayouts.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

namespace {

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

QString upsertXmlTag(QString block, const QString &tag, const QString &value, const QString &indent)
{
    const QRegularExpression re(QStringLiteral("<%1>[^<]*</%1>").arg(tag));
    const QString replacement = QStringLiteral("<%1>%2</%1>").arg(tag, value);
    if (re.match(block).hasMatch()) {
        block.replace(re, replacement);
        return block;
    }
    return QStringLiteral("\n") + indent + replacement + block;
}

QString updateWindowDecorationsRule(QString xml, bool windowDecorations)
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

} // namespace

QStringList LabwcConfig::discoverCursorThemes(const QStringList &searchDirs)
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

LabwcConfig::EnvConfig LabwcConfig::parseEnvironmentText(const QString &text)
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
            cfg.toggleShortcut = KeyboardLayouts::shortcutFromGrpOptions(val);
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

QString LabwcConfig::updateEnvironmentText(const QString &existing,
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

    const QString grpStr = KeyboardLayouts::grpOptionForShortcut(shortcutId);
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

LabwcConfig::RcConfig LabwcConfig::parseRcXmlText(const QString &xml)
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

QString LabwcConfig::updateRcXmlText(const QString &existingXml,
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

QString LabwcConfig::migrateMissingKeybinds(const QString &userXml, const QString &systemXml)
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

QString LabwcConfig::migrateMissingSections(const QString &userXml, const QString &systemXml)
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

bool LabwcConfig::migrateUserRcXml(const QString &userDir, const QString &systemDir)
{
    const QString userRc = userDir + QStringLiteral("/rc.xml");
    const QString sysRc = systemDir + QStringLiteral("/rc.xml");
    if (!QFileInfo::exists(userRc) || !QFileInfo::exists(sysRc))
        return false;

    const QString existing = IniFile::readText(userRc);
    const QString sysText = IniFile::readText(sysRc);
    QString migrated = migrateMissingKeybinds(existing, sysText);
    migrated = migrateMissingSections(migrated, sysText);
    if (migrated == existing)
        return true;
    return IniFile::writeText(userRc, migrated);
}

bool LabwcConfig::ensureUserConfigDir(const QString &userDir, const QString &systemDir)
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
        if (!IniFile::writeText(ud.filePath(QStringLiteral("rc.xml")), kMinimalRcXml))
            return false;
    }
    return true;
}
