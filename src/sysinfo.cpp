#include "sysinfo.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QLocale>
#include <QUrl>
#include <algorithm>
#include <pwd.h>
#include <unistd.h>

static QString readAll(const QString &p)
{
    QFile f(p);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

SysInfo::SysInfo()
{
    m_login = qEnvironmentVariable("USER");
    if (const passwd *pw = getpwuid(getuid())) {
        m_login = QString::fromLocal8Bit(pw->pw_name);
        m_userName = QString::fromLocal8Bit(pw->pw_gecos).section(',', 0, 0).trimmed();
    }
    if (m_userName.isEmpty()) m_userName = m_login;
    if (qEnvironmentVariableIsSet("TESSERA_DISPLAY_NAME")) m_userName = qEnvironmentVariable("TESSERA_DISPLAY_NAME");
    m_host = QSysInfo::machineHostName();
    for (const QString &p : { QDir::homePath() + "/.face", QDir::homePath() + "/.face.icon", "/var/lib/AccountsService/icons/" + m_login }) {
        if (QFileInfo(p).isReadable() && QFileInfo(p).isFile()) { m_avatar = QUrl::fromLocalFile(p).toString(); break; }
    }
    const QString cpuinfo = readAll("/proc/cpuinfo");
    for (const QString &l : cpuinfo.split('\n')) if (l.startsWith("model name")) { m_cpuModel = l.section(':', 1).trimmed(); break; }
    // Название дистрибутива из /etc/os-release, версия ядра и видеоадаптер для «О системе».
    for (const QString &l : readAll("/etc/os-release").split('\n')) {
        if (l.startsWith("PRETTY_NAME=") || (m_osName.isEmpty() && l.startsWith("NAME="))) {
            m_osName = l.section('=', 1).trimmed();
            if (m_osName.size() >= 2 && m_osName.startsWith('"') && m_osName.endsWith('"'))
                m_osName = m_osName.mid(1, m_osName.size() - 2);
        }
    }
    m_kernelVersion = QSysInfo::kernelType() + " " + QSysInfo::kernelVersion();
    const QString lspci = QStandardPaths::findExecutable("lspci");
    if (!lspci.isEmpty()) {
        QProcess p;
        p.start(lspci, { "-nn" });
        if (!p.waitForFinished(1500)) {
            p.kill();
            p.waitForFinished(500);
        }
        if (p.exitStatus() == QProcess::NormalExit) {
            for (const QString &l : QString::fromUtf8(p.readAllStandardOutput()).split('\n')) {
                if (!l.contains("VGA compatible controller") && !l.contains("3D controller")
                    && !l.contains("Display controller")) continue;
                const int idx = l.indexOf("]: ");
                m_gpuModel = idx >= 0 ? l.mid(idx + 3).trimmed() : l.section(':', 2).trimmed();
                if (!m_gpuModel.isEmpty()) break;
            }
        }
    }
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &SysInfo::poll);
    poll();
}

void SysInfo::setActive(bool a)
{
    if (a == active()) return;
    if (a) { poll(); m_timer.start(); } else m_timer.stop();
    emit activeChanged();
}

void SysInfo::poll()
{
    // CPU: разница счётчиков /proc/stat
    const QStringList f = readAll("/proc/stat").section('\n', 0, 0).split(' ', Qt::SkipEmptyParts);
    if (f.size() > 5) {
        quint64 total = 0;
        for (int i = 1; i < f.size(); ++i) total += f[i].toULongLong();
        const quint64 idle = f[4].toULongLong() + (f.size() > 5 ? f[5].toULongLong() : 0);
        if (m_lastTotal && total > m_lastTotal) m_cpu = 1.0 - double(idle - m_lastIdle) / double(total - m_lastTotal);
        m_lastIdle = idle; m_lastTotal = total;
    }
    // Память
    quint64 memTotal = 0, memAvail = 0;
    for (const QString &l : readAll("/proc/meminfo").split('\n')) {
        if (l.startsWith("MemTotal:")) memTotal = l.split(' ', Qt::SkipEmptyParts).value(1).toULongLong();
        else if (l.startsWith("MemAvailable:")) memAvail = l.split(' ', Qt::SkipEmptyParts).value(1).toULongLong();
    }
    if (memTotal) {
        m_mem = 1.0 - double(memAvail) / double(memTotal);
        m_memText = QString("%1 из %2 ГБ").arg(QLocale().toString((memTotal - memAvail) / 1048576.0, 'f', 1), QLocale().toString(memTotal / 1048576.0, 'f', 0));
    }
    // Время работы
    const qint64 up = readAll("/proc/uptime").section(' ', 0, 0).toDouble();
    const qint64 d = up / 86400, h = (up % 86400) / 3600, m = (up % 3600) / 60;
    m_uptime = d > 0 ? QString("%1 д %2 ч").arg(d).arg(h) : QString("%1 ч %2 мин").arg(h).arg(m);
    // Батарея
    m_battery = -1;
    QDirIterator it("/sys/class/power_supply", QDir::Dirs | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        const QString p = it.next();
        if (readAll(p + "/type") != "Battery") continue;
        m_battery = readAll(p + "/capacity").toInt();
        m_charging = readAll(p + "/status") == "Charging";
        break;
    }
    emit updated();
}

QStringList SysInfo::pictures(int max) const
{
    QStringList dirs = { QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) };
    const QString env = qEnvironmentVariable("TESSERA_PICTURES");
    if (!env.isEmpty()) dirs = { env };
    QList<QFileInfo> files;
    for (const QString &dir : dirs) {
        QDirIterator it(dir, { "*.jpg", "*.jpeg", "*.png", "*.webp", "*.JPG", "*.JPEG", "*.PNG" }, QDir::Files, QDirIterator::Subdirectories);
        int guard = 0;
        while (it.hasNext() && guard++ < 4000) {
            const QFileInfo fi(it.next());
            if (fi.size() > 16 * 1024) files << fi; // мелкие иконки и превью не берём
        }
    }
    std::sort(files.begin(), files.end(), [](const QFileInfo &a, const QFileInfo &b) { return a.lastModified() > b.lastModified(); });
    QStringList out;
    for (const QFileInfo &fi : files) { out << QUrl::fromLocalFile(fi.absoluteFilePath()).toString(); if (out.size() >= max) break; }
    return out;
}

QStringList SysInfo::existingFiles(const QStringList &files) const
{
    // Список выбранных пользователем фото обычно небольшой, а проверка — только
    // stat() без чтения самих изображений: вызывается при сборке плитки, не на кадр.
    QStringList out;
    out.reserve(files.size());
    for (const QString &s : files) {
        if (s.isEmpty()) continue;
        const QUrl url(s);
        const QString path = url.isLocalFile() ? url.toLocalFile() : s;
        if (QFileInfo(path).isFile()) out << s;
    }
    return out;
}
