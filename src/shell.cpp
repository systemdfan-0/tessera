#include "shell.h"
#include "store.h"

#include <QCoreApplication>
#include <QDebug>
#include <QLocalSocket>
#include <unistd.h>

QString Shell::socketName() { return QStringLiteral("tessera-shell-%1").arg(getuid()); }

bool Shell::listenOrForward(const QString &command)
{
    QLocalSocket probe;
    probe.connectToServer(socketName());
    bool connected = probe.waitForConnected(300);
    if (!connected) {
        // Один повторный попытки достаточно, чтобы не отобрать сокет у живого,
        // но занятого экземпляра. Если и она не удалась — владелец мёртв.
        probe.abort();
        probe.connectToServer(socketName());
        connected = probe.waitForConnected(300);
    }
    if (connected) {
        const QByteArray payload = command.toUtf8() + '\n';
        if (probe.write(payload) == payload.size() && probe.waitForBytesWritten(300)) {
            probe.disconnectFromServer();
            return false;
        }
        qWarning() << "tessera-shell: stale instance did not accept" << command;
    }

    // Удаляем хвост от упавшего процесса: иначе новый экземпляр не сможет
    // занять имя и сеанс останется без оболочки после падения композитора.
    if (QLocalServer::removeServer(socketName()))
        qWarning() << "tessera-shell: removed stale socket" << socketName();
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(socketName())) {
        qWarning() << "tessera-shell: cannot listen on" << socketName()
                   << m_server.errorString();
        return true;
    }
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *s = m_server.nextPendingConnection()) {
            connect(s, &QLocalSocket::readyRead, s, [this, s] {
                const QString cmd = QString::fromUtf8(s->readAll()).trimmed();
                if (cmd.startsWith(QLatin1String("wallpaper "))) emit wallpaperRequested(cmd.mid(10));
                else if (cmd == "settings") emit settingsRequested();
                else if (cmd.startsWith(QLatin1String("pcsettings"))) {
                    const QString category = cmd.startsWith(QLatin1String("pcsettings:")) ? cmd.mid(11) : QString();
                    emit pcSettingsRequested(category);
                }
                else if (cmd == "charms") emit charmsRequested();
                else if (cmd == "glance") emit glanceRequested();
                else if (cmd == "switcher") emit switcherRequested();
                else if (cmd == "search") emit searchRequested();
                else if (cmd == "layout-next") emit layoutNextRequested();
                else if (cmd == "clipboard") emit clipboardRequested();
                else if (cmd == "notifications") emit notificationsRequested();
                else if (cmd == "volume-up") emit volumeUpRequested();
                else if (cmd == "volume-down") emit volumeDownRequested();
                else if (cmd == "mute") emit muteRequested();
                else if (cmd == "mic-mute") emit micMuteRequested();
                else if (cmd == "brightness-up") emit brightnessUpRequested();
                else if (cmd == "brightness-down") emit brightnessDownRequested();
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
