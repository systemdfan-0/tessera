#include "autostart.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <utility>

namespace {

bool truthy(const QString &value)
{
    const QString v = value.trimmed();
    return v.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0
        || v.compare(QLatin1String("yes"), Qt::CaseInsensitive) == 0
        || v == QLatin1String("1");
}

bool sameDesktop(const QString &a, const QString &b)
{
    return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0;
}

// Терминал для записей с Terminal=true. Список тот же, что в Launcher, но
// без зависимости от AppModel: автозапуск не должен тянуть каталог приложений.
QStringList terminalPrefix()
{
    const QString env = qEnvironmentVariable("TERMINAL").trimmed();
    if (!env.isEmpty()) return { env, QStringLiteral("-e") };
    const QList<QStringList> known = {
        { QStringLiteral("kgx"), QStringLiteral("--") },
        { QStringLiteral("ptyxis"), QStringLiteral("--") },
        { QStringLiteral("gnome-terminal"), QStringLiteral("--") },
        { QStringLiteral("konsole"), QStringLiteral("-e") },
        { QStringLiteral("kitty") },
        { QStringLiteral("alacritty"), QStringLiteral("-e") },
        { QStringLiteral("foot") },
        { QStringLiteral("wezterm"), QStringLiteral("start"), QStringLiteral("--") }
    };
    for (const QStringList &term : known) {
        if (!QStandardPaths::findExecutable(term.first()).isEmpty()) return term;
    }
    return {};
}

} // namespace

Autostart::Autostart(QObject *parent)
    : QObject(parent)
{
    reload(desktopNames(qEnvironmentVariable("XDG_CURRENT_DESKTOP")));
}

QStringList Autostart::splitList(const QString &value)
{
    QStringList out;
    for (const QString &part : value.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString item = part.trimmed();
        if (!item.isEmpty() && !out.contains(item)) out.append(item);
    }
    return out;
}

QStringList Autostart::desktopNames(const QString &xdgCurrentDesktop)
{
    QStringList out;
    for (const QString &part : xdgCurrentDesktop.split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
        const QString name = part.trimmed();
        if (!name.isEmpty()) out.append(name);
    }
    return out;
}

QVariantMap Autostart::parseDesktopEntry(const QString &text, const QString &fileName)
{
    QVariantMap values;
    bool inMainGroup = false;
    for (const QString &rawLine : text.split(QLatin1Char('\n'))) {
        QString line = rawLine;
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) continue;
        if (trimmed.startsWith(QLatin1Char('['))) {
            inMainGroup = trimmed == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!inMainGroup) continue;
        const int eq = trimmed.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        values.insert(trimmed.left(eq).trimmed(), trimmed.mid(eq + 1).trimmed());
    }

    QVariantMap entry;
    entry.insert(QStringLiteral("fileName"), fileName);
    entry.insert(QStringLiteral("path"), QString());
    entry.insert(QStringLiteral("type"), values.value(QStringLiteral("Type")));
    entry.insert(QStringLiteral("name"), values.value(QStringLiteral("Name")));
    entry.insert(QStringLiteral("icon"), values.value(QStringLiteral("Icon")));
    entry.insert(QStringLiteral("exec"), values.value(QStringLiteral("Exec")));
    entry.insert(QStringLiteral("workdir"), values.value(QStringLiteral("Path")));
    entry.insert(QStringLiteral("terminal"), truthy(values.value(QStringLiteral("Terminal")).toString()));
    entry.insert(QStringLiteral("hidden"), truthy(values.value(QStringLiteral("Hidden")).toString()));
    entry.insert(QStringLiteral("onlyShowIn"), splitList(values.value(QStringLiteral("OnlyShowIn")).toString()));
    entry.insert(QStringLiteral("notShowIn"), splitList(values.value(QStringLiteral("NotShowIn")).toString()));
    entry.insert(QStringLiteral("tryExec"), values.value(QStringLiteral("TryExec")));

    // X-GNOME-Autostart-enabled по умолчанию включён; false — единственное
    // значение, которое по общему соглашению выключает автозапуск.
    entry.insert(QStringLiteral("gnomeEnabled"),
                 values.contains(QStringLiteral("X-GNOME-Autostart-enabled"))
                     ? truthy(values.value(QStringLiteral("X-GNOME-Autostart-enabled")).toString())
                     : true);
    entry.insert(QStringLiteral("enabled"), false);
    return entry;
}

bool Autostart::shownIn(const QVariantMap &entry, const QStringList &desktops)
{
    const QStringList only = entry.value(QStringLiteral("onlyShowIn")).toStringList();
    const QStringList notIn = entry.value(QStringLiteral("notShowIn")).toStringList();

    auto intersects = [&desktops](const QStringList &list) {
        for (const QString &wanted : list) {
            for (const QString &current : desktops) {
                if (sameDesktop(wanted, current)) return true;
            }
        }
        return false;
    };

    if (!only.isEmpty() && !intersects(only)) return false;
    if (!notIn.isEmpty() && intersects(notIn)) return false;
    return true;
}

bool Autostart::tryExecSatisfied(const QString &tryExec)
{
    const QString program = tryExec.trimmed();
    if (program.isEmpty()) return true;
    if (QDir::isAbsolutePath(program)) {
        const QFileInfo fi(program);
        return fi.exists() && fi.isExecutable();
    }
    return !QStandardPaths::findExecutable(program).isEmpty();
}

bool Autostart::isEnabledEntry(const QVariantMap &entry, const QStringList &desktops)
{
    const QString type = entry.value(QStringLiteral("type")).toString().trimmed();
    if (!type.isEmpty() && type.compare(QLatin1String("Application"), Qt::CaseInsensitive) != 0)
        return false;
    if (entry.value(QStringLiteral("hidden")).toBool()) return false;
    if (!entry.value(QStringLiteral("gnomeEnabled"), true).toBool()) return false;
    if (!shownIn(entry, desktops)) return false;
    if (!tryExecSatisfied(entry.value(QStringLiteral("tryExec")).toString())) return false;
    return !execArguments(entry).isEmpty();
}

QStringList Autostart::execArguments(const QVariantMap &entry)
{
    const QString exec = entry.value(QStringLiteral("exec")).toString().trimmed();
    if (exec.isEmpty()) return {};

    const QString name = entry.value(QStringLiteral("name")).toString();
    const QString icon = entry.value(QStringLiteral("icon")).toString();
    const QString file = entry.value(QStringLiteral("path")).toString();

    QStringList out;
    for (const QString &token : QProcess::splitCommand(exec)) {
        QString current;
        for (int i = 0; i < token.size(); ++i) {
            const QChar c = token.at(i);
            if (c != QLatin1Char('%') || i + 1 >= token.size()) {
                current += c;
                continue;
            }
            const QChar code = token.at(++i);
            switch (code.unicode()) {
            case '%':
                current += QLatin1Char('%');
                break;
            case 'c':
                current += name;
                break;
            case 'k':
                current += file;
                break;
            case 'i':
                // %i разворачивается в два аргумента: --icon и значение Icon.
                if (!icon.isEmpty()) {
                    if (!current.isEmpty()) {
                        out.append(current);
                        current.clear();
                    }
                    out.append(QStringLiteral("--icon"));
                    out.append(icon);
                }
                break;
            case 'f':
            case 'F':
            case 'u':
            case 'U':
            case 'd':
            case 'D':
            case 'n':
            case 'N':
            case 'v':
            case 'm':
                // Файловых аргументов у автозапуска нет — код просто убираем.
                break;
            default:
                // Неизвестный код по спецификации отбрасывается.
                break;
            }
        }
        if (!current.isEmpty()) out.append(current);
    }

    if (entry.value(QStringLiteral("terminal")).toBool() && !out.isEmpty()) {
        const QStringList term = terminalPrefix();
        if (!term.isEmpty()) out = term + out;
    }
    return out;
}

QString Autostart::markerFileName(const QString &sessionId)
{
    QString safe = sessionId.trimmed();
    if (safe.isEmpty()) safe = QStringLiteral("default");
    for (QChar &c : safe) {
        if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char('_'))
            c = QLatin1Char('_');
    }
    return QStringLiteral("tessera-autostart-") + safe + QStringLiteral(".done");
}

QVariantList Autostart::mergeEntries(const QVariantList &systemEntries,
                                     const QVariantList &userEntries)
{
    // Имя файла — ключ переопределения: пользовательский .desktop с тем же
    // именем полностью заменяет системный (включая Hidden=true).
    QMap<QString, QVariantMap> merged;
    for (const QVariant &v : systemEntries) {
        const QVariantMap entry = v.toMap();
        const QString key = entry.value(QStringLiteral("fileName")).toString();
        if (!key.isEmpty() && !merged.contains(key)) merged.insert(key, entry);
    }
    for (const QVariant &v : userEntries) {
        const QVariantMap entry = v.toMap();
        const QString key = entry.value(QStringLiteral("fileName")).toString();
        if (!key.isEmpty()) merged.insert(key, entry);
    }

    QVariantList out;
    for (const QVariantMap &entry : std::as_const(merged)) out.append(entry);
    return out;
}

QStringList Autostart::systemAutostartDirs()
{
    QString xdg = qEnvironmentVariable("XDG_CONFIG_DIRS");
    if (xdg.trimmed().isEmpty()) xdg = QStringLiteral("/etc/xdg");
    QStringList dirs;
    for (const QString &base : xdg.split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
        const QString dir = QDir(base.trimmed()).filePath(QStringLiteral("autostart"));
        if (!dirs.contains(dir)) dirs.append(dir);
    }
    return dirs;
}

QString Autostart::userAutostartDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/autostart");
}

QVariantList Autostart::loadDir(const QString &dir)
{
    QVariantList out;
    const QFileInfoList files = QDir(dir).entryInfoList(
        { QStringLiteral("*.desktop") }, QDir::Files | QDir::Readable, QDir::Name);
    for (const QFileInfo &fi : files) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) continue;
        QVariantMap entry = parseDesktopEntry(QString::fromUtf8(f.readAll()), fi.fileName());
        entry.insert(QStringLiteral("path"), fi.absoluteFilePath());
        out.append(entry);
    }
    return out;
}

void Autostart::reload(const QStringList &desktops)
{
    QVariantList systemEntries;
    for (const QString &dir : systemAutostartDirs())
        systemEntries.append(loadDir(dir));

    const QVariantList merged = mergeEntries(systemEntries, loadDir(userAutostartDir()));

    QVariantList entries;
    entries.reserve(merged.size());
    for (const QVariant &v : merged) {
        QVariantMap entry = v.toMap();
        entry.insert(QStringLiteral("enabled"), isEnabledEntry(entry, desktops));
        entries.append(entry);
    }
    m_entries = entries;
    emit changed();
}

bool Autostart::runOnce()
{
    const QStringList desktops = desktopNames(qEnvironmentVariable("XDG_CURRENT_DESKTOP"));
    bool tesseraSession = false;
    for (const QString &name : desktops) {
        if (sameDesktop(name, QStringLiteral("Tessera"))) {
            tesseraSession = true;
            break;
        }
    }
    if (!tesseraSession) return false;

    const QString runtimeDir = qEnvironmentVariable("XDG_RUNTIME_DIR").trimmed();
    if (runtimeDir.isEmpty()) return false;

    const QString markerDir = QDir(runtimeDir).filePath(QStringLiteral("tessera"));
    if (!QDir().mkpath(markerDir)) return false;

    // В маркер входит и сессия logind, и дисплей: вложенный композитор с тем же
    // XDG_SESSION_ID получает свой маркер, а перезапуск оболочки — тот же.
    QStringList sessionParts;
    const QString sessionId = qEnvironmentVariable("XDG_SESSION_ID").trimmed();
    const QString waylandDisplay = qEnvironmentVariable("WAYLAND_DISPLAY").trimmed();
    const QString display = qEnvironmentVariable("DISPLAY").trimmed();
    if (!sessionId.isEmpty()) sessionParts.append(sessionId);
    if (!waylandDisplay.isEmpty()) sessionParts.append(waylandDisplay);
    if (!display.isEmpty()) sessionParts.append(display);
    if (sessionParts.isEmpty()) sessionParts.append(QStringLiteral("default"));
    const QString markerPath = QDir(markerDir).filePath(markerFileName(sessionParts.join(QLatin1Char('-'))));
    if (QFileInfo::exists(markerPath)) return false;

    // Маркер пишем до запуска: падение отдельного приложения не должно
    // приводить к повторному запуску всех программ при рестарте оболочки.
    QFile marker(markerPath);
    if (!marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    marker.write(QStringLiteral("Tessera autostart, session %1\n").arg(sessionId).toUtf8());
    marker.close();

    reload(desktops);

    int launched = 0;
    for (const QVariant &v : std::as_const(m_entries)) {
        const QVariantMap entry = v.toMap();
        if (!entry.value(QStringLiteral("enabled")).toBool()) continue;

        QStringList argv = execArguments(entry);
        if (argv.isEmpty()) continue;
        const QString program = argv.takeFirst();

        QString workdir = entry.value(QStringLiteral("workdir")).toString().trimmed();
        if (workdir.isEmpty() || !QFileInfo(workdir).isDir()) workdir = QDir::homePath();

        if (QProcess::startDetached(program, argv, workdir)) ++launched;
    }
    return launched > 0;
}
