#include "updates.h"

#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>

static constexpr int kMaxPackages = 20;
static constexpr int kIntervalMs = 60 * 60 * 1000;
static constexpr int kFirstDelayMs = 3000;
static constexpr int kKillMs = 120 * 1000;

Updates::Updates()
{
    const auto has = [](const char *n) { return !QStandardPaths::findExecutable(QString::fromLatin1(n)).isEmpty(); };
    if (has("pacman")) {
        m_backend = QStringLiteral("pacman");
        if (has("checkupdates")) {
            m_available = true;
            m_program = QStringLiteral("checkupdates");
        } else {
            m_error = QStringLiteral("Установите pacman-contrib");
        }
    } else if (has("dnf")) {
        m_backend = QStringLiteral("dnf");
        m_available = true;
        m_program = QStringLiteral("dnf");
        m_args = { QStringLiteral("check-update"), QStringLiteral("-q") };
    } else if (has("apt")) {
        m_backend = QStringLiteral("apt");
        m_available = true;
        m_program = QStringLiteral("apt");
        m_args = { QStringLiteral("list"), QStringLiteral("--upgradable") };
    }

    m_periodic.setInterval(kIntervalMs);
    connect(&m_periodic, &QTimer::timeout, this, &Updates::refresh);
    m_first.setSingleShot(true);
    m_first.setInterval(kFirstDelayMs);
    connect(&m_first, &QTimer::timeout, this, &Updates::refresh);
    m_kill.setSingleShot(true);
    m_kill.setInterval(kKillMs);
    connect(&m_kill, &QTimer::timeout, this, [this] {
        if (m_proc) m_proc->kill();
    });
}

void Updates::setActive(bool a)
{
    if (m_active == a) return;
    m_active = a;
    if (a) {
        m_periodic.start();
        // Первая проверка — через пару секунд, если данных ещё нет или они устарели
        if (!m_lastChecked.isValid() || m_lastChecked.msecsTo(QDateTime::currentDateTime()) > kIntervalMs)
            m_first.start();
    } else {
        m_periodic.stop();
        m_first.stop();
    }
    emit activeChanged();
}

void Updates::refresh()
{
    if (m_checking || !m_available) return;
    m_checking = true;
    m_error.clear();
    emit changed();

    m_proc = new QProcess(this);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LANG"), QStringLiteral("C"));
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    m_proc->setProcessEnvironment(env);
    m_proc->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_proc, &QProcess::finished, this, &Updates::finish);
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) fail(QStringLiteral("Не удалось запустить проверку"));
    });
    m_proc->start(m_program, m_args);
    m_kill.start();
}

void Updates::fail(const QString &msg)
{
    m_kill.stop();
    if (m_proc) {
        m_proc->disconnect(this);
        m_proc->deleteLater();
        m_proc = nullptr;
    }
    m_checking = false;
    m_error = msg;
    m_count = -1;
    m_packages.clear();
    emit changed();
}

void Updates::finish(int code, QProcess::ExitStatus st)
{
    m_kill.stop();
    const QString out = QString::fromUtf8(m_proc->readAllStandardOutput());
    m_proc->disconnect(this);
    m_proc->deleteLater();
    m_proc = nullptr;

    if (st != QProcess::NormalExit) {
        fail(QStringLiteral("Проверка прервана (таймаут)"));
        return;
    }
    QStringList names;
    bool ok = true;
    if (m_backend == QLatin1String("pacman")) {
        if (code == 0) names = parsePacman(out);
        else if (code != 2) ok = false; // 2 — обновлений нет
    } else if (m_backend == QLatin1String("dnf")) {
        if (code == 100) names = parseDnf(out);
        else if (code != 0) ok = false;
    } else {
        if (code == 0) names = parseApt(out);
        else ok = false;
    }
    if (!ok) {
        fail(QStringLiteral("Не удалось проверить обновления"));
        return;
    }
    m_checking = false;
    m_error.clear();
    m_count = int(names.size());
    m_packages = names.mid(0, kMaxPackages);
    m_lastChecked = QDateTime::currentDateTime();
    emit changed();
}

// «name old -> new»
QStringList Updates::parsePacman(const QString &out)
{
    QStringList r;
    for (const QString &line : out.split(u'\n')) {
        if (!line.contains(QLatin1String("->"))) continue;
        const QString name = line.trimmed().section(QLatin1Char(' '), 0, 0);
        if (!name.isEmpty()) r << name;
    }
    return r;
}

// «name.arch  version  repo»; секция Obsoleting Packages и всё после неё игнорируется
QStringList Updates::parseDnf(const QString &out)
{
    QStringList r;
    static const QRegularExpression ws(QStringLiteral("\\s+"));
    for (const QString &raw : out.split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) continue;
        if (line.startsWith(QLatin1String("Obsoleting"), Qt::CaseInsensitive)) break;
        const QStringList f = line.split(ws, Qt::SkipEmptyParts);
        if (f.size() < 3) continue;
        const QString &name = f.at(0);
        const int dot = name.lastIndexOf(u'.');
        if (dot <= 0) continue; // не пакет (служебная строка)
        r << name.left(dot);
    }
    return r;
}

// «name/suite version arch [upgradable from: x]»
QStringList Updates::parseApt(const QString &out)
{
    QStringList r;
    for (const QString &raw : out.split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1String("Listing"))
            || line.startsWith(QLatin1String("WARN")) || line.startsWith(QLatin1String("N:"))
            || line.startsWith(QLatin1String("W:")) || line.startsWith(QLatin1String("E:")))
            continue;
        const int slash = line.indexOf(u'/');
        const int space = line.indexOf(u' ');
        if (slash <= 0 || (space >= 0 && space < slash)) continue;
        r << line.left(slash);
    }
    return r;
}
