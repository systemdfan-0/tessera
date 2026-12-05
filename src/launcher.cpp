#include "launcher.h"
#include "appmodel.h"

#include <QDebug>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

// Exec= по спецификации: убираем %f %u и т.п., %i → --icon, %c → имя, %k → путь к .desktop
QStringList Launcher::expandExec(const QString &exec, const QString &name, const QString &icon, const QString &file)
{
    const QStringList raw = QProcess::splitCommand(exec);
    QStringList out;
    for (QString arg : raw) {
        if (arg == "%f" || arg == "%F" || arg == "%u" || arg == "%U" || arg == "%d" || arg == "%D" || arg == "%n" || arg == "%N" || arg == "%v" || arg == "%m")
            continue;
        if (arg == "%i") { if (!icon.isEmpty()) out << "--icon" << icon; continue; }
        QString res;
        for (int i = 0; i < arg.size(); ++i) {
            if (arg[i] == '%' && i + 1 < arg.size()) {
                const QChar c = arg[++i];
                if (c == '%') res += '%';
                else if (c == 'c') res += name;
                else if (c == 'k') res += file;
                // остальные коды без файлов просто отбрасываем
            } else res += arg[i];
        }
        if (!res.isEmpty()) out << res;
    }
    return out;
}

bool Launcher::start(const QStringList &argv, const QString &dir)
{
    if (argv.isEmpty()) return false;
    QStringList args = argv;
    const QString prog = args.takeFirst();
    // systemd-run кладёт приложение в свой scope: оно не умрёт вместе с оболочкой
    if (!QStandardPaths::findExecutable("systemd-run").isEmpty() && qEnvironmentVariableIsSet("XDG_RUNTIME_DIR")) {
        QStringList sargs = { "--user", "--scope", "--quiet", "--collect", "--", prog };
        sargs << args;
        if (QProcess::startDetached("systemd-run", sargs, dir)) return true;
    }
    return QProcess::startDetached(prog, args, dir);
}

QStringList Launcher::terminal()
{
    const QString envTerm = qEnvironmentVariable("TERMINAL");
    if (!envTerm.isEmpty()) return { envTerm, "-e" };
    const QList<QStringList> known = { { "kgx", "--" }, { "ptyxis", "--" }, { "gnome-terminal", "--" }, { "konsole", "-e" },
                                       { "kitty" }, { "alacritty", "-e" }, { "foot" }, { "wezterm", "start", "--" } };
    for (const QStringList &t : known) if (!QStandardPaths::findExecutable(t.first()).isEmpty()) return t;
    return { "xterm", "-e" };
}

bool Launcher::runCommand(const QString &command, bool inTerminal)
{
    const QString cmd = command.trimmed();
    if (cmd.isEmpty()) return false;
    QStringList argv;
    if (inTerminal) {
        const QString shell = qEnvironmentVariable("SHELL", "/bin/sh");
        // после команды терминал остаётся открытым
        argv = terminal() + QStringList { shell, "-c", cmd + "; exec " + shell };
    } else argv = { "/bin/sh", "-c", cmd };
    if (m_dryRun) { qInfo().noquote() << "[dry-run] run" << argv.join(' '); return true; }
    return start(argv, QDir::homePath());
}

bool Launcher::launch(const QString &appId)
{
    const AppEntry *a = AppModel::instance()->entry(appId);
    if (!a) return false;
    QStringList argv = expandExec(a->exec, a->name, a->icon, a->file);
    if (a->terminal) argv = terminal() + argv;
    const QString dir = a->path.isEmpty() ? QDir::homePath() : a->path;
    if (m_dryRun) { qInfo().noquote() << "[dry-run] launch" << argv.join(' '); emit launched(appId); return true; }
    const bool ok = start(argv, dir);
    if (ok) emit launched(appId);
    else qWarning() << "Tessera: не удалось запустить" << appId << argv;
    return ok;
}

bool Launcher::openPath(const QString &path)
{
    if (m_dryRun) { qInfo().noquote() << "[dry-run] open" << path; return true; }
    return start({ "xdg-open", path }, QDir::homePath());
}

bool Launcher::openTerminal()
{
    const QString envTerm = qEnvironmentVariable("TERMINAL");
    QString prog;
    if (!envTerm.isEmpty() && !QStandardPaths::findExecutable(envTerm).isEmpty()) {
        prog = envTerm;
    } else {
        for (const char *cand : { "kitty", "alacritty", "foot", "konsole", "xfce4-terminal", "xterm", "kgx", "ptyxis", "gnome-terminal" }) {
            if (!QStandardPaths::findExecutable(QLatin1String(cand)).isEmpty()) {
                prog = QLatin1String(cand);
                break;
            }
        }
    }
    if (prog.isEmpty()) return false;
    if (m_dryRun) { qInfo().noquote() << "[dry-run] terminal" << prog; return true; }
    return start({ prog }, QDir::homePath());
}

QString Launcher::folder(const QString &kind) const
{
    QStandardPaths::StandardLocation loc = QStandardPaths::HomeLocation;
    if (kind == "documents") loc = QStandardPaths::DocumentsLocation;
    else if (kind == "downloads") loc = QStandardPaths::DownloadLocation;
    else if (kind == "pictures") loc = QStandardPaths::PicturesLocation;
    else if (kind == "music") loc = QStandardPaths::MusicLocation;
    else if (kind == "videos") loc = QStandardPaths::MoviesLocation;
    return QStandardPaths::writableLocation(loc);
}

bool Launcher::power(const QString &action)
{
    QStringList argv;
    if (action == "suspend") argv = { "systemctl", "suspend" };
    else if (action == "reboot") argv = { "systemctl", "reboot" };
    else if (action == "poweroff") argv = { "systemctl", "poweroff" };
    else if (action == "logout") {
        const QString sid = qEnvironmentVariable("XDG_SESSION_ID");
        argv = sid.isEmpty() ? QStringList { "loginctl", "terminate-user", qEnvironmentVariable("USER") } : QStringList { "loginctl", "terminate-session", sid };
    } else return false;
    if (m_dryRun) { qInfo().noquote() << "[dry-run] power" << argv.join(' '); return true; }
    return QProcess::startDetached(argv.takeFirst(), argv);
}
