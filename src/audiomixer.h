#pragma once
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantList>
#include "singleton.h"

// Полное управление звуком через PipeWire (pw-dump) и wpctl:
// список устройств вывода/ввода, выбор устройства по умолчанию и микшер приложений.
class AudioMixer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QVariantList sinks READ sinks NOTIFY changed)
    Q_PROPERTY(QVariantList sources READ sources NOTIFY changed)
    Q_PROPERTY(QVariantList streams READ streams NOTIFY changed)
    Q_PROPERTY(int defaultSinkId READ defaultSinkId NOTIFY changed)
    Q_PROPERTY(int defaultSourceId READ defaultSourceId NOTIFY changed)

public:
    struct Snapshot {
        QVariantList sinks;
        QVariantList sources;
        QVariantList streams;
        int defaultSinkId = -1;
        int defaultSourceId = -1;
    };

    TESSERA_SINGLETON(AudioMixer)
    explicit AudioMixer(QObject *parent = nullptr);

    bool available() const { return m_available; }
    QVariantList sinks() const { return m_sinks; }
    QVariantList sources() const { return m_sources; }
    QVariantList streams() const { return m_streams; }
    int defaultSinkId() const { return m_defaultSinkId; }
    int defaultSourceId() const { return m_defaultSourceId; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setDefaultSink(int id);
    Q_INVOKABLE void setDefaultSource(int id);
    Q_INVOKABLE void setNodeVolume(int id, double volume);
    Q_INVOKABLE void toggleNodeMute(int id);

    // Чистая функция разбора JSON из pw-dump (покрыта тестом)
    static Snapshot parsePwDump(const QByteArray &json);

signals:
    void changed();

private:
    void pumpVolume(int id);
    bool updateCachedVolume(int id, double volume);
    bool toggleCachedMute(int id);

    bool m_available = false;
    bool m_refreshing = false;
    bool m_pendingRefresh = false;
    QVariantList m_sinks;
    QVariantList m_sources;
    QVariantList m_streams;
    int m_defaultSinkId = -1;
    int m_defaultSourceId = -1;

    QSet<int> m_volBusy;
    QHash<int, double> m_volWanted;
};
