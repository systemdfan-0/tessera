#pragma once
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// Что играет сейчас: любой плеер с MPRIS (Spotify, браузер, VLC, Rhythmbox…)
class Media : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool hasPlayer READ hasPlayer NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QString artUrl READ artUrl NOTIFY changed)
    Q_PROPERTY(QString player READ player NOTIFY changed)
public:
    TESSERA_SINGLETON(Media)
    Media();
    bool active() const { return m_timer.isActive(); }
    void setActive(bool a);
    bool hasPlayer() const { return !m_service.isEmpty(); }
    bool playing() const { return m_playing; }
    QString title() const { return m_title; }
    QString artist() const { return m_artist; }
    QString artUrl() const { return m_art; }
    QString player() const { return m_player; }
    Q_INVOKABLE void playPause();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

signals:
    void activeChanged();
    void changed();

private:
    void poll();
    void call(const QString &method);
    QTimer m_timer;
    QString m_service, m_title, m_artist, m_art, m_player;
    bool m_playing = false;
};
