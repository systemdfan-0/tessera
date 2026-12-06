#include "quicksettings.h"

#include <QProcess>
#include <QStandardPaths>
#include <cmath>
#include <memory>

static constexpr int kKillMs = 5000;   // зависшую утилиту убиваем через 5 с

QuickSettings::QuickSettings()
{
    m_timer.setInterval(5000);
    connect(&m_timer, &QTimer::timeout, this, &QuickSettings::refresh);
}

void QuickSettings::setActive(bool a)
{
    if (a == active()) return;
    if (a) {
        m_timer.start();
        refresh();
    } else {
        m_timer.stop();
    }
    emit activeChanged();
}

// ---- разбор ----

QuickSettings::Volume QuickSettings::parseWpctl(const QString &out)
{
    Volume v;
    const QStringList parts = out.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() < 2 || parts[0] != QLatin1String("Volume:")) return v;
    bool ok = false;
    const double d = parts[1].toDouble(&ok);
    if (!ok || d < 0 || !std::isfinite(d)) return v;
    v.ok = true;
    v.raw = d;
    v.muted = out.contains(QLatin1String("[MUTED]"));
    return v;
}

QuickSettings::Brightness QuickSettings::parseBrightnessctl(const QString &out)
{
    Brightness b;
    // device,class,current,percent%,max
    for (const QString &line : out.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList f = line.trimmed().split(QLatin1Char(','));
        if (f.size() < 5 || f[1] != QLatin1String("backlight")) continue;
        bool okCur = false, okMax = false;
        const double cur = f[2].toDouble(&okCur);
        const double max = f[4].toDouble(&okMax);
        if (okCur && okMax && max > 0) {
            b.ok = true;
            b.value = qBound(0.0, cur / max, 1.0);
            return b;
        }
        QString p = f[3];
        p.remove(QLatin1Char('%'));
        bool okP = false;
        const double pc = p.toDouble(&okP);
        if (okP) {
            b.ok = true;
            b.value = qBound(0.0, pc / 100.0, 1.0);
            return b;
        }
    }
    return b;
}

int QuickSettings::parseNmcliRadio(const QString &out)
{
    const QString s = out.trimmed().toLower();
    if (s == QLatin1String("enabled")) return 1;
    if (s == QLatin1String("disabled")) return 0;
    return -1;
}

int QuickSettings::parseBluetoothctl(const QString &out)
{
    for (const QString &line : out.split(QLatin1Char('\n'))) {
        const QString l = line.trimmed();
        if (!l.startsWith(QLatin1String("Powered:"))) continue;
        const QString v = l.mid(8).trimmed().toLower();
        if (v == QLatin1String("yes")) return 1;
        if (v == QLatin1String("no")) return 0;
    }
    return -1;
}

double QuickSettings::clampVolumeStep(double current, double delta)
{
    if (!std::isfinite(current)) current = 0.0;
    if (!std::isfinite(delta)) delta = 0.0;
    // Клавиши громкости никогда не выводят выше 100 % (в отличие от ползунка
    // микшера приложений, где AudioMixer разрешает до 150 %).
    return qBound(0.0, current + delta, 1.0);
}

double QuickSettings::clampBrightnessStep(double current, double delta)
{
    if (!std::isfinite(current)) current = 0.05;
    if (!std::isfinite(delta)) delta = 0.0;
    // Ниже 5 % экран стал бы чёрным — тот же предел, что и у ползунка.
    return qBound(0.05, current + delta, 1.0);
}

// ---- процессы ----

bool QuickSettings::have(const QString &tool)
{
    return !QStandardPaths::findExecutable(tool).isEmpty();
}

void QuickSettings::run(const QString &tool, const QStringList &args, Done done)
{
    const QString exe = QStandardPaths::findExecutable(tool);
    if (exe.isEmpty()) {
        done(false, QString());
        return;
    }
    auto *p = new QProcess;
    auto *kill = new QTimer(p);
    kill->setSingleShot(true);
    // Результат отдаём ровно один раз: по завершению, ошибке запуска или таймауту
    auto finished = std::make_shared<bool>(false);
    auto finish = [p, done, finished](bool ok) {
        if (*finished) return;
        *finished = true;
        const QString out = QString::fromUtf8(p->readAllStandardOutput());
        p->deleteLater();
        done(ok, out);
    };
    QObject::connect(kill, &QTimer::timeout, p, [p] { p->kill(); });
    QObject::connect(p, &QProcess::errorOccurred, p, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) finish(false);
    });
    QObject::connect(p, &QProcess::finished, p, [finish](int code, QProcess::ExitStatus st) {
        finish(st == QProcess::NormalExit && code == 0);
    });
    p->start(exe, args);
    kill->start(kKillMs);
}

// ---- чтение ----

void QuickSettings::refresh()
{
    readVolume();
    readBrightness();
    readWifi();
    readBluetooth();
}

void QuickSettings::readVolume()
{
    if (m_reading[0] || m_volBusy || m_volPending) return;   // во время записи не затираем значение
    if (!have(QStringLiteral("wpctl"))) {
        if (m_hasVolume) { m_hasVolume = false; emit changed(); }
        return;
    }
    m_reading[0] = true;
    run(QStringLiteral("wpctl"), { QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@") },
        [this](bool ok, const QString &out) {
            m_reading[0] = false;
            if (m_volBusy || m_volPending) return;
            const Volume v = ok ? parseWpctl(out) : Volume();
            if (v.ok != m_hasVolume || (v.ok && (v.raw != m_volumeRaw || v.muted != m_muted))) {
                m_hasVolume = v.ok;
                m_volumeRaw = v.ok ? v.raw : 0;
                m_muted = v.ok && v.muted;
                emit changed();
            }
        });
}

void QuickSettings::readMic()
{
    if (!have(QStringLiteral("wpctl"))) return;
    run(QStringLiteral("wpctl"), { QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@") },
        [this](bool ok, const QString &out) {
            const Volume v = ok ? parseWpctl(out) : Volume();
            if (!v.ok) return;
            if (!m_hasMic || v.muted != m_micMuted) {
                m_hasMic = true;
                m_micMuted = v.muted;
                emit changed();
            }
        });
}

void QuickSettings::readBrightness()
{
    if (m_reading[1] || m_briBusy || m_briPending) return;
    if (!have(QStringLiteral("brightnessctl"))) {
        if (m_hasBrightness) { m_hasBrightness = false; emit changed(); }
        return;
    }
    m_reading[1] = true;
    run(QStringLiteral("brightnessctl"), { QStringLiteral("-m") }, [this](bool ok, const QString &out) {
        m_reading[1] = false;
        if (m_briBusy || m_briPending) return;
        const Brightness b = ok ? parseBrightnessctl(out) : Brightness();
        if (b.ok != m_hasBrightness || (b.ok && b.value != m_brightness)) {
            m_hasBrightness = b.ok;
            m_brightness = b.ok ? b.value : 0;
            emit changed();
        }
    });
}

void QuickSettings::readWifi()
{
    if (m_reading[2]) return;
    if (!have(QStringLiteral("nmcli"))) {
        if (m_hasWifi) { m_hasWifi = false; emit changed(); }
        return;
    }
    m_reading[2] = true;
    run(QStringLiteral("nmcli"), { QStringLiteral("radio"), QStringLiteral("wifi") }, [this](bool ok, const QString &out) {
        m_reading[2] = false;
        const int r = ok ? parseNmcliRadio(out) : -1;
        const bool has = r >= 0, on = r == 1;
        if (has != m_hasWifi || on != m_wifi) {
            m_hasWifi = has;
            m_wifi = on;
            emit changed();
        }
    });
}

void QuickSettings::readBluetooth()
{
    if (m_reading[3]) return;
    if (!have(QStringLiteral("bluetoothctl"))) {
        if (m_hasBluetooth) { m_hasBluetooth = false; emit changed(); }
        return;
    }
    m_reading[3] = true;
    run(QStringLiteral("bluetoothctl"), { QStringLiteral("show") }, [this](bool ok, const QString &out) {
        m_reading[3] = false;
        const int r = ok ? parseBluetoothctl(out) : -1;
        const bool has = r >= 0, on = r == 1;
        if (has != m_hasBluetooth || on != m_bluetooth) {
            m_hasBluetooth = has;
            m_bluetooth = on;
            emit changed();
        }
    });
}

// ---- запись ----

void QuickSettings::setVolume(double v)
{
    if (!m_hasVolume || std::isnan(v)) return;
    m_volWanted = qBound(0.0, v, 1.0);
    m_volPending = true;
    if (m_volumeRaw != m_volWanted) {   // сразу показываем в интерфейсе
        m_volumeRaw = m_volWanted;
        emit changed();
    }
    pumpVolume();
}

void QuickSettings::pumpVolume()
{
    if (m_volBusy || !m_volPending) return;
    m_volPending = false;
    m_volBusy = true;
    const double v = m_volWanted;
    run(QStringLiteral("wpctl"),
        { QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@"), QString::number(v, 'f', 2) },
        [this](bool, const QString &) {
            m_volBusy = false;
            if (m_volPending) pumpVolume();
            else readVolume();
        });
}

void QuickSettings::toggleMute()
{
    if (!m_hasVolume) return;
    m_muted = !m_muted;
    emit changed();
    run(QStringLiteral("wpctl"), { QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SINK@"), QStringLiteral("toggle") },
        [this](bool, const QString &) { readVolume(); });
}

void QuickSettings::setBrightness(double v)
{
    if (!m_hasBrightness || std::isnan(v)) return;
    m_briWanted = qBound(0.05, v, 1.0);   // ниже 5% не опускаем: экран станет чёрным
    m_briPending = true;
    if (m_brightness != m_briWanted) {
        m_brightness = m_briWanted;
        emit changed();
    }
    pumpBrightness();
}

void QuickSettings::pumpBrightness()
{
    if (m_briBusy || !m_briPending) return;
    m_briPending = false;
    m_briBusy = true;
    const int pct = qMax(5, int(std::lround(m_briWanted * 100.0)));
    run(QStringLiteral("brightnessctl"), { QStringLiteral("-q"), QStringLiteral("set"), QString::number(pct) + QLatin1Char('%') },
        [this](bool, const QString &) {
            m_briBusy = false;
            if (m_briPending) pumpBrightness();
            else readBrightness();
        });
}

void QuickSettings::setWifi(bool on)
{
    if (!m_hasWifi) return;
    m_wifi = on;
    emit changed();
    run(QStringLiteral("nmcli"), { QStringLiteral("radio"), QStringLiteral("wifi"), on ? QStringLiteral("on") : QStringLiteral("off") },
        [this](bool, const QString &) { readWifi(); });
}

void QuickSettings::setBluetooth(bool on)
{
    if (!m_hasBluetooth) return;
    m_bluetooth = on;
    emit changed();
    run(QStringLiteral("bluetoothctl"), { QStringLiteral("power"), on ? QStringLiteral("on") : QStringLiteral("off") },
        [this](bool, const QString &) { readBluetooth(); });
}

// ---- команды клавиш мультимедиа ----
//
// Это единственные места, где шаг клавиш меняет значение. Если утилиты нет,
// метод молча выходит: в тестовом окружении и на машинах без PipeWire
// команды становятся no-op, OSD не появляется и системные значения не трогаются.

void QuickSettings::stepVolume(double delta)
{
    if (!have(QStringLiteral("wpctl")) || !std::isfinite(delta)) return;
    const bool burst = m_volStepClock.isValid() && m_volStepClock.elapsed() < 1500;
    m_volStepClock.restart();
    if (m_hasVolume && burst) {
        m_volumeRaw = clampVolumeStep(m_volumeRaw, delta);
        emit changed();
        m_volWanted = m_volumeRaw;
        m_volPending = true;
        pumpVolume();
        emit commandApplied(QStringLiteral("volume"));
        return;
    }

    m_volStepPending += delta;
    if (m_volStepReading) return;
    m_volStepReading = true;
    run(QStringLiteral("wpctl"), { QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@") },
        [this](bool ok, const QString &out) {
            m_volStepReading = false;
            const double deltaTotal = m_volStepPending;
            m_volStepPending = 0;
            const Volume v = ok ? parseWpctl(out) : Volume();
            if (!v.ok) return;
            m_hasVolume = true;
            m_muted = v.muted;
            m_volumeRaw = clampVolumeStep(v.raw, deltaTotal);
            emit changed();
            m_volWanted = m_volumeRaw;
            m_volPending = true;
            pumpVolume();
            emit commandApplied(QStringLiteral("volume"));
        });
}

void QuickSettings::toggleMuteCommand()
{
    if (!have(QStringLiteral("wpctl"))) return;
    if (m_hasVolume) {
        toggleMute();
        emit commandApplied(QStringLiteral("mute"));
        return;
    }

    run(QStringLiteral("wpctl"), { QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@") },
        [this](bool ok, const QString &out) {
            const Volume v = ok ? parseWpctl(out) : Volume();
            if (!v.ok) return;
            m_hasVolume = true;
            m_volumeRaw = v.raw;
            m_muted = !v.muted;
            emit changed();
            run(QStringLiteral("wpctl"),
                { QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                  v.muted ? QStringLiteral("0") : QStringLiteral("1") },
                [this](bool, const QString &) { readVolume(); });
            emit commandApplied(QStringLiteral("mute"));
        });
}

void QuickSettings::toggleMicMuteCommand()
{
    if (!have(QStringLiteral("wpctl"))) return;
    run(QStringLiteral("wpctl"), { QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@") },
        [this](bool ok, const QString &out) {
            const Volume v = ok ? parseWpctl(out) : Volume();
            if (!v.ok) return;
            m_hasMic = true;
            m_micMuted = !v.muted;
            emit changed();
            run(QStringLiteral("wpctl"),
                { QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@"),
                  v.muted ? QStringLiteral("0") : QStringLiteral("1") },
                [this](bool, const QString &) { readMic(); });
            emit commandApplied(QStringLiteral("mic"));
        });
}

void QuickSettings::stepBrightness(double delta)
{
    if (!have(QStringLiteral("brightnessctl")) || !std::isfinite(delta)) return;
    const bool burst = m_briStepClock.isValid() && m_briStepClock.elapsed() < 1500;
    m_briStepClock.restart();
    if (m_hasBrightness && burst) {
        m_brightness = clampBrightnessStep(m_brightness, delta);
        emit changed();
        m_briWanted = m_brightness;
        m_briPending = true;
        pumpBrightness();
        emit commandApplied(QStringLiteral("brightness"));
        return;
    }

    m_briStepPending += delta;
    if (m_briStepReading) return;
    m_briStepReading = true;
    run(QStringLiteral("brightnessctl"), { QStringLiteral("-m") }, [this](bool ok, const QString &out) {
        m_briStepReading = false;
        const double deltaTotal = m_briStepPending;
        m_briStepPending = 0;
        const Brightness b = ok ? parseBrightnessctl(out) : Brightness();
        if (!b.ok) return;
        m_hasBrightness = true;
        m_brightness = clampBrightnessStep(b.value, deltaTotal);
        emit changed();
        m_briWanted = m_brightness;
        m_briPending = true;
        pumpBrightness();
        emit commandApplied(QStringLiteral("brightness"));
    });
}
