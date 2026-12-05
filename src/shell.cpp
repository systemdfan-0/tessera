#include "shell.h"
#include "store.h"

#include <QCoreApplication>
#include <QLocalSocket>
#include <unistd.h>

QString Shell::socketName() { return QStringLiteral("tessera-shell-%1").arg(getuid()); }

bool Shell::listenOrForward(const QString &command)
{
    QLocalSocket probe;
    probe.connectToServer(socketName());
    if (probe.waitForConnected(300)) {
        probe.write(command.toUtf8() + '\n');
        probe.waitForBytesWritten(300);
        probe.disconnectFromServer();
        return false;
    }
    QLocalServer::removeServer(socketName()); // хвост от упавшего процесса
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(socketName())) return true;
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *s = m_server.nextPendingConnection()) {
            connect(s, &QLocalSocket::readyRead, s, [this, s] {
                const QString cmd = QString::fromUtf8(s->readAll()).trimmed();
                if (cmd.startsWith(QLatin1String("wallpaper "))) emit wallpaperRequested(cmd.mid(10));
                else if (cmd == "settings") emit settingsRequested();
                else if (cmd == "charms") emit charmsRequested();
                else if (cmd == "glance") emit glanceRequested();
                else if (cmd == "switcher") emit switcherRequested();
                else if (cmd == "search") emit searchRequested();
                else if (cmd == "show") emit showRequested();
                else if (cmd == "hide") emit hideRequested();
                else if (cmd == "quit") quit();
                else emit toggleRequested();
            });
            connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        }
    });
    return true;
}

void Shell::quit()
{
    Store::instance()->flush();
    QCoreApplication::quit();
}
