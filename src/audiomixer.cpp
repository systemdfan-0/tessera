#include "audiomixer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

namespace {

constexpr int kPwTimeoutMs = 5000;

void runAsync(const QString &tool,
              const QStringList &args,
              std::function<void(bool ok, const QByteArray &out)> done)
{
    const QString exe = QStandardPaths::findExecutable(tool);
    if (exe.isEmpty()) {
        done(false, {});
        return;
    }
    auto *p = new QProcess;
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    auto finished = std::make_shared<bool>(false);
    auto complete = [p, done, finished](bool ok) {
        if (*finished) return;
        *finished = true;
        const QByteArray out = p->readAllStandardOutput();
        p->deleteLater();
        done(ok, out);
    };
    QObject::connect(timer, &QTimer::timeout, p, [p] { p->kill(); });
    QObject::connect(p, &QProcess::errorOccurred, p, [complete](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) complete(false);
    });
    QObject::connect(p, &QProcess::finished, p, [complete](int code, QProcess::ExitStatus status) {
        complete(status == QProcess::NormalExit && code == 0);
    });
    p->start(exe, args);
    timer->start(kPwTimeoutMs);
}

bool extractNodeAudioProps(const QJsonObject &obj, double &volumeOut, bool &mutedOut)
{
    volumeOut = 1.0;
    mutedOut = false;
    const QJsonArray propsList = obj.value(QLatin1String("info"))
                                     .toObject()
                                     .value(QLatin1String("params"))
                                     .toObject()
                                     .value(QLatin1String("Props"))
                                     .toArray();

    bool found = false;
    for (const QJsonValue &entryVal : propsList) {
        const QJsonObject p = entryVal.toObject();
        if (p.contains(QLatin1String("mute"))) {
            mutedOut = p.value(QLatin1String("mute")).toBool(false);
            found = true;
        }
        if (p.contains(QLatin1String("channelVolumes"))) {
            const QJsonArray chans = p.value(QLatin1String("channelVolumes")).toArray();
            if (!chans.isEmpty()) {
                double maxLinear = 0.0;
                for (const QJsonValue &cv : chans) {
                    const double val = qMax(0.0, cv.toDouble(0.0));
                    if (val > maxLinear) maxLinear = val;
                }
                // PipeWire хранит громкость в кубической шкале (wpctl работает в кубическом корне)
                volumeOut = std::cbrt(maxLinear);
                found = true;
            }
        } else if (!found && p.contains(QLatin1String("volume"))) {
            const double val = qMax(0.0, p.value(QLatin1String("volume")).toDouble(1.0));
            volumeOut = std::cbrt(val);
            found = true;
        }
    }
    volumeOut = qBound(0.0, volumeOut, 1.5);
    return found;
}

QString resolveStreamIcon(const QString &appBinary, const QString &appIcon, const QString &appName)
{
    if (!appIcon.trimmed().isEmpty()) return appIcon.trimmed();
    if (!appBinary.trimmed().isEmpty()) return appBinary.trimmed().toLower();
    if (!appName.trimmed().isEmpty()) return appName.trimmed().toLower();
    return QStringLiteral("audio-x-generic");
}

} // namespace

AudioMixer::AudioMixer(QObject *parent)
    : QObject(parent)
{
    m_available = !QStandardPaths::findExecutable(QStringLiteral("pw-dump")).isEmpty()
               && !QStandardPaths::findExecutable(QStringLiteral("wpctl")).isEmpty();
}

AudioMixer::Snapshot AudioMixer::parsePwDump(const QByteArray &json)
{
    Snapshot snap;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isArray())
        return snap;

    const QJsonArray arr = doc.array();
    QString defaultSinkName;
    QString configuredSinkName;
    QString defaultSourceName;
    QString configuredSourceName;

    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        if (obj.value(QLatin1String("type")).toString() != QLatin1String("PipeWire:Interface:Metadata"))
            continue;
        const QString metaName = obj.value(QLatin1String("props")).toObject().value(QLatin1String("metadata.name")).toString();
        if (metaName != QLatin1String("default"))
            continue;

        const QJsonArray meta = obj.value(QLatin1String("metadata")).toArray();
        for (const QJsonValue &mv : meta) {
            const QJsonObject entry = mv.toObject();
            const QString key = entry.value(QLatin1String("key")).toString();
            const QString name = entry.value(QLatin1String("value")).toObject().value(QLatin1String("name")).toString();
            if (name.isEmpty()) continue;
            if (key == QLatin1String("default.audio.sink")) defaultSinkName = name;
            else if (key == QLatin1String("default.configured.audio.sink")) configuredSinkName = name;
            else if (key == QLatin1String("default.audio.source")) defaultSourceName = name;
            else if (key == QLatin1String("default.configured.audio.source")) configuredSourceName = name;
        }
    }

    const QString targetSink = defaultSinkName.isEmpty() ? configuredSinkName : defaultSinkName;
    const QString targetSource = defaultSourceName.isEmpty() ? configuredSourceName : defaultSourceName;

    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        if (obj.value(QLatin1String("type")).toString() != QLatin1String("PipeWire:Interface:Node"))
            continue;

        const int id = obj.value(QLatin1String("id")).toInt(-1);
        if (id < 0) continue;

        const QJsonObject props = obj.value(QLatin1String("info")).toObject().value(QLatin1String("props")).toObject();
        const QString mediaClass = props.value(QLatin1String("media.class")).toString();
        const QString nodeName = props.value(QLatin1String("node.name")).toString();
        const QString nodeDesc = props.value(QLatin1String("node.description")).toString();
        const QString appName = props.value(QLatin1String("application.name")).toString();
        const QString mediaName = props.value(QLatin1String("media.name")).toString();

        double vol = 1.0;
        bool muted = false;
        extractNodeAudioProps(obj, vol, muted);

        if (mediaClass == QLatin1String("Audio/Sink")) {
            const bool isDef = !targetSink.isEmpty() && nodeName == targetSink;
            if (isDef) snap.defaultSinkId = id;
            QVariantMap m;
            m.insert(QStringLiteral("id"), id);
            m.insert(QStringLiteral("name"), nodeName);
            m.insert(QStringLiteral("description"), nodeDesc.isEmpty() ? nodeName : nodeDesc);
            m.insert(QStringLiteral("volume"), vol);
            m.insert(QStringLiteral("muted"), muted);
            m.insert(QStringLiteral("isDefault"), isDef);
            snap.sinks.append(m);
        } else if (mediaClass == QLatin1String("Audio/Source")) {
            const bool isDef = !targetSource.isEmpty() && nodeName == targetSource;
            if (isDef) snap.defaultSourceId = id;
            QVariantMap m;
            m.insert(QStringLiteral("id"), id);
            m.insert(QStringLiteral("name"), nodeName);
            m.insert(QStringLiteral("description"), nodeDesc.isEmpty() ? nodeName : nodeDesc);
            m.insert(QStringLiteral("volume"), vol);
            m.insert(QStringLiteral("muted"), muted);
            m.insert(QStringLiteral("isDefault"), isDef);
            snap.sources.append(m);
        } else if (mediaClass == QLatin1String("Stream/Output/Audio")) {
            if (appName.compare(QLatin1String("tessera-shell"), Qt::CaseInsensitive) == 0)
                continue;
            const QString displayName = !appName.isEmpty() ? appName : (!nodeDesc.isEmpty() ? nodeDesc : nodeName);
            QVariantMap m;
            m.insert(QStringLiteral("id"), id);
            m.insert(QStringLiteral("name"), displayName);
            m.insert(QStringLiteral("appName"), appName);
            m.insert(QStringLiteral("mediaName"), mediaName);
            m.insert(QStringLiteral("volume"), vol);
            m.insert(QStringLiteral("muted"), muted);
            m.insert(QStringLiteral("iconName"), resolveStreamIcon(
                props.value(QLatin1String("application.process.binary")).toString(),
                props.value(QLatin1String("application.icon-name")).toString(),
                appName));
            snap.streams.append(m);
        }
    }

    auto sortByDefaultThenName = [](QVariantList &list) {
        std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
            const QVariantMap ma = a.toMap();
            const QVariantMap mb = b.toMap();
            if (ma.value(QStringLiteral("isDefault")).toBool() != mb.value(QStringLiteral("isDefault")).toBool())
                return ma.value(QStringLiteral("isDefault")).toBool();
            return QString::localeAwareCompare(ma.value(QStringLiteral("description")).toString(),
                                               mb.value(QStringLiteral("description")).toString()) < 0;
        });
    };
    sortByDefaultThenName(snap.sinks);
    sortByDefaultThenName(snap.sources);
    std::sort(snap.streams.begin(), snap.streams.end(), [](const QVariant &a, const QVariant &b) {
        return QString::localeAwareCompare(a.toMap().value(QStringLiteral("name")).toString(),
                                           b.toMap().value(QStringLiteral("name")).toString()) < 0;
    });
    return snap;
}

void AudioMixer::refresh()
{
    const bool avail = !QStandardPaths::findExecutable(QStringLiteral("pw-dump")).isEmpty()
                    && !QStandardPaths::findExecutable(QStringLiteral("wpctl")).isEmpty();
    if (avail != m_available) {
        m_available = avail;
        emit changed();
    }
    if (!m_available) return;

    if (m_refreshing) {
        m_pendingRefresh = true;
        return;
    }
    m_refreshing = true;
    runAsync(QStringLiteral("pw-dump"), {}, [this](bool ok, const QByteArray &out) {
        m_refreshing = false;
        if (ok) {
            const Snapshot s = parsePwDump(out);
            m_sinks = s.sinks;
            m_sources = s.sources;
            m_streams = s.streams;
            m_defaultSinkId = s.defaultSinkId;
            m_defaultSourceId = s.defaultSourceId;
            // При активном перетаскивании ползунка сохраняем последнее локально заданное значение
            for (auto it = m_volWanted.constBegin(); it != m_volWanted.constEnd(); ++it)
                updateCachedVolume(it.key(), it.value());
            emit changed();
        }
        if (m_pendingRefresh) {
            m_pendingRefresh = false;
            refresh();
        }
    });
}

void AudioMixer::setDefaultSink(int id)
{
    if (!m_available || id <= 0) return;
    runAsync(QStringLiteral("wpctl"), { QStringLiteral("set-default"), QString::number(id) },
             [this](bool, const QByteArray &) { refresh(); });
}

void AudioMixer::setDefaultSource(int id)
{
    if (!m_available || id <= 0) return;
    runAsync(QStringLiteral("wpctl"), { QStringLiteral("set-default"), QString::number(id) },
             [this](bool, const QByteArray &) { refresh(); });
}

bool AudioMixer::updateCachedVolume(int id, double volume)
{
    bool updated = false;
    auto patchList = [&](QVariantList &list) {
        for (int i = 0; i < list.size(); ++i) {
            QVariantMap m = list.at(i).toMap();
            if (m.value(QStringLiteral("id")).toInt() == id) {
                m.insert(QStringLiteral("volume"), volume);
                list[i] = m;
                updated = true;
            }
        }
    };
    patchList(m_sinks);
    patchList(m_sources);
    patchList(m_streams);
    return updated;
}

bool AudioMixer::toggleCachedMute(int id)
{
    bool updated = false;
    auto patchList = [&](QVariantList &list) {
        for (int i = 0; i < list.size(); ++i) {
            QVariantMap m = list.at(i).toMap();
            if (m.value(QStringLiteral("id")).toInt() == id) {
                m.insert(QStringLiteral("muted"), !m.value(QStringLiteral("muted")).toBool());
                list[i] = m;
                updated = true;
            }
        }
    };
    patchList(m_sinks);
    patchList(m_sources);
    patchList(m_streams);
    return updated;
}

void AudioMixer::setNodeVolume(int id, double volume)
{
    if (!m_available || id <= 0 || std::isnan(volume)) return;
    const double clamped = qBound(0.0, volume, 1.5);
    m_volWanted.insert(id, clamped);
    if (updateCachedVolume(id, clamped))
        emit changed();
    pumpVolume(id);
}

void AudioMixer::pumpVolume(int id)
{
    if (m_volBusy.contains(id) || !m_volWanted.contains(id)) return;
    const double val = m_volWanted.take(id);
    m_volBusy.insert(id);
    runAsync(QStringLiteral("wpctl"),
             { QStringLiteral("set-volume"), QStringLiteral("-l"), QStringLiteral("1.5"),
               QString::number(id), QString::number(val, 'f', 2) },
             [this, id](bool, const QByteArray &) {
                 m_volBusy.remove(id);
                 if (m_volWanted.contains(id)) pumpVolume(id);
                 else refresh();
             });
}

void AudioMixer::toggleNodeMute(int id)
{
    if (!m_available || id <= 0) return;
    if (toggleCachedMute(id))
        emit changed();
    runAsync(QStringLiteral("wpctl"), { QStringLiteral("set-mute"), QString::number(id), QStringLiteral("toggle") },
             [this](bool, const QByteArray &) { refresh(); });
}
