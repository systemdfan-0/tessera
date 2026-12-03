#include "media.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusVariant>

static const char *kPath = "/org/mpris/MediaPlayer2";
static const char *kPlayer = "org.mpris.MediaPlayer2.Player";

Media::Media()
{
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &Media::poll);
}

void Media::setActive(bool a)
{
    if (a == active()) return;
    if (a) { poll(); m_timer.start(); } else m_timer.stop();
    emit activeChanged();
}

static QVariant prop(const QString &service, const char *iface, const QString &name)
{
    QDBusInterface props(service, kPath, "org.freedesktop.DBus.Properties", QDBusConnection::sessionBus());
    props.setTimeout(400);
    QDBusReply<QDBusVariant> r = props.call("Get", QString::fromLatin1(iface), name);
    return r.isValid() ? r.value().variant() : QVariant();
}

void Media::poll()
{
    QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    if (!bus) return;
    const QStringList names = bus->registeredServiceNames().value();
    QString chosen, fallback;
    for (const QString &n : names) {
        if (!n.startsWith("org.mpris.MediaPlayer2.")) continue;
        const QString status = prop(n, kPlayer, "PlaybackStatus").toString();
        if (status == "Playing") { chosen = n; break; }
        if (fallback.isEmpty() && status == "Paused") fallback = n;
    }
    if (chosen.isEmpty()) chosen = fallback;

    QString title, artist, art, player;
    bool playing = false;
    if (!chosen.isEmpty()) {
        playing = prop(chosen, kPlayer, "PlaybackStatus").toString() == "Playing";
        QVariantMap meta;
        const QVariant mv = prop(chosen, kPlayer, "Metadata");
        if (mv.canConvert<QDBusArgument>()) mv.value<QDBusArgument>() >> meta;
        else meta = mv.toMap();
        title = meta.value("xesam:title").toString();
        const QVariant av = meta.value("xesam:artist");
        artist = av.canConvert<QStringList>() ? av.toStringList().join(", ") : av.toString();
        art = meta.value("mpris:artUrl").toString();
        player = prop(chosen, "org.mpris.MediaPlayer2", "Identity").toString();
    }
    if (chosen != m_service || title != m_title || artist != m_artist || art != m_art || playing != m_playing || player != m_player) {
        m_service = chosen; m_title = title; m_artist = artist; m_art = art; m_playing = playing; m_player = player;
        emit changed();
    }
}

void Media::call(const QString &method)
{
    if (m_service.isEmpty()) return;
    QDBusInterface p(m_service, kPath, kPlayer, QDBusConnection::sessionBus());
    p.setTimeout(500);
    p.call(QDBus::NoBlock, method);
    QTimer::singleShot(300, this, &Media::poll);
}

void Media::playPause() { call("PlayPause"); }
void Media::next() { call("Next"); }
void Media::previous() { call("Previous"); }
