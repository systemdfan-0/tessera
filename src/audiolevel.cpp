#include "audiolevel.h"

#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {
// Логарифмическая шкала: -60 дБFS → 0, 0 дБFS → 1 (обычная музыка ≈ -25…-15 дБ → 0.4…0.75)
double toScale(double rms)
{
    if (rms <= 1e-6)
        return 0;
    return std::clamp((20.0 * std::log10(rms) + 60.0) / 60.0, 0.0, 1.0);
}
// Быстрая атака, медленное затухание
double smooth(double cur, double target)
{
    return cur + (target - cur) * (target > cur ? 0.7 : 0.12);
}
constexpr double kBassCoef = 0.0846; // 1 - exp(-2π·150/11025)
}

void LevelMeter::reset()
{
    *this = LevelMeter();
}

int LevelMeter::feed(const int16_t *s, int n)
{
    int blocks = 0;
    for (int i = 0; i < n; ++i) {
        const double x = s[i] / 32768.0;
        m_lp1 += kBassCoef * (x - m_lp1);
        m_lp2 += kBassCoef * (m_lp1 - m_lp2);
        m_sumAll += x * x;
        m_sumBass += m_lp2 * m_lp2;
        if (++m_fill == kBlock) {
            block();
            ++blocks;
        }
    }
    return blocks;
}

void LevelMeter::feedSilence()
{
    m_sumAll = m_sumBass = 0;
    m_lp1 = m_lp2 = 0;
    m_fill = kBlock;
    block();
}

void LevelMeter::block()
{
    const double rms = std::sqrt(m_sumAll / kBlock);
    const double bassRms = std::sqrt(m_sumBass / kBlock);
    m_sumAll = m_sumBass = 0;
    m_fill = 0;
    m_clock += kBlock;
    m_level = smooth(m_level, toScale(rms));
    m_bass = smooth(m_bass, toScale(bassRms));
    // Бит: энергия баса резко выше среднего за ~1 с, не чаще раза в 250 мс
    if (m_avg == 0 && bassRms > 0.01)
        m_avg = bassRms; // начало звука не считаем битом
    const bool gap = m_clock - m_lastBeat >= kRate / 4;
    if (gap && bassRms > 0.01 && bassRms > 1.4 * m_avg) {
        m_lastBeat = m_clock;
        ++m_beats;
    }
    m_avg += (bassRms - m_avg) / 30.0;
}

AudioLevel::AudioLevel()
{
    m_program = QStandardPaths::findExecutable(QStringLiteral("pw-record"));
    m_decay.setInterval(33);
    connect(&m_decay, &QTimer::timeout, this, &AudioLevel::decayStep);
}

AudioLevel::~AudioLevel()
{
    if (m_proc) {
        m_proc->disconnect(this);
        m_proc->kill();
        m_proc->waitForFinished(500);
    }
}

void AudioLevel::setActive(bool a)
{
    if (m_active == a)
        return;
    m_active = a;
    if (a) {
        m_decay.stop();
        start();
    } else {
        stop();
        m_decay.start(); // плавно гасим уровень до нуля
    }
    emit activeChanged();
}

void AudioLevel::start()
{
    if (!available() || m_proc)
        return;
    // Не чаще одного запуска в 10 с (повтор после неожиданной смерти процесса)
    if (m_hadStart && m_sinceStart.elapsed() < 10000) {
        QTimer::singleShot(10000 - m_sinceStart.elapsed(), this, [this] { if (m_active) start(); });
        return;
    }
    m_hadStart = true;
    m_sinceStart.start();
    m_sinceEmit.start();
    m_pending.clear();
    m_meter.reset();
    m_proc = new QProcess(this);
    m_proc->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_proc, &QProcess::readyReadStandardOutput, this, &AudioLevel::readData);
    connect(m_proc, &QProcess::finished, this, &AudioLevel::onFinished);
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            onFinished();
    });
    // Монитор вывода (stream.capture.sink), а не микрофон; сырой s16le моно в stdout
    // pw-record при записи в pipe буферизует stdout по 4 КБ (~190 мс) — снимаем буферизацию через stdbuf
    QStringList args = {
        QStringLiteral("-a"),
        QStringLiteral("-P"),
        QStringLiteral("{ stream.capture.sink=true media.name=\"Tessera level meter\" "
                       "node.name=\"tessera-level-meter\" node.passive=true }"),
        QStringLiteral("--rate"), QStringLiteral("11025"),
        QStringLiteral("--channels"), QStringLiteral("1"),
        QStringLiteral("--format"), QStringLiteral("s16"),
        QStringLiteral("--latency"), QStringLiteral("40ms"),
        QStringLiteral("-"),
    };
    QString program = m_program;
    const QString stdbuf = QStandardPaths::findExecutable(QStringLiteral("stdbuf"));
    if (!stdbuf.isEmpty()) {
        args.prepend(m_program);
        args.prepend(QStringLiteral("-o0"));
        program = stdbuf; // stdbuf делает exec, PID остаётся тем же
    }
    m_proc->start(program, args);
    emit runningChanged();
}

void AudioLevel::stop()
{
    if (!m_proc)
        return;
    QProcess *p = m_proc;
    m_proc = nullptr;
    p->disconnect(this);
    p->kill();
    p->waitForFinished(300);
    p->deleteLater();
    m_pending.clear();
    emit runningChanged();
}

void AudioLevel::onFinished()
{
    if (!m_proc)
        return;
    m_proc->deleteLater();
    m_proc = nullptr;
    emit runningChanged();
    if (m_active)
        QTimer::singleShot(std::max<qint64>(0, 10000 - m_sinceStart.elapsed()), this, [this] { if (m_active) start(); });
    else
        m_decay.start();
}

void AudioLevel::readData()
{
    if (!m_proc)
        return;
    m_pending += m_proc->readAllStandardOutput();
    const int n = int(m_pending.size() / 2);
    if (n == 0)
        return;
    const int16_t *s = reinterpret_cast<const int16_t *>(m_pending.constData()); // little-endian хост
    const int blocks = m_meter.feed(s, n);
    m_pending.remove(0, n * 2);
    if (blocks > 0)
        publish();
}

void AudioLevel::publish()
{
    const int beats = m_meter.beats();
    m_meter.clearBeats();
    if (m_sinceEmit.elapsed() >= 28 || beats > 0) {
        m_sinceEmit.restart();
        emit levelChanged();
    }
    if (beats > 0)
        emit beat();
}

void AudioLevel::decayStep()
{
    m_meter.feedSilence();
    m_meter.clearBeats();
    if (m_meter.level() < 0.005 && m_meter.bass() < 0.005) {
        m_meter.reset();
        m_decay.stop();
    }
    emit levelChanged();
}
