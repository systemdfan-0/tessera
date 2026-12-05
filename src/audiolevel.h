#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <cstdint>
#include "singleton.h"

// Чистый DSP без Qt: int16-моно → громкость, бас и биты.
// Обработка блоками по ~33 мс; время считается по числу сэмплов (детерминированно для тестов).
class LevelMeter
{
public:
    static constexpr int kRate = 11025;
    static constexpr int kBlock = 368; // ≈ 33.4 мс → не чаще 30 Гц

    // Подаёт сэмплы; возвращает число завершённых блоков. Биты копятся в beats()
    int feed(const int16_t *samples, int count);
    // Один блок тишины (для затухания после остановки)
    void feedSilence();
    void reset();

    double level() const { return m_level; }
    double bass() const { return m_bass; }
    int beats() const { return m_beats; }
    void clearBeats() { m_beats = 0; }

private:
    void block();
    double m_level = 0, m_bass = 0;
    double m_lp1 = 0, m_lp2 = 0;       // два однополюсных ФНЧ (~150 Гц, -12 дБ/окт)
    double m_sumAll = 0, m_sumBass = 0;
    int m_fill = 0;
    double m_avg = 0;                  // скользящее среднее энергии баса (~1 с)
    qint64 m_clock = 0, m_lastBeat = -1000000; // в сэмплах
    int m_beats = 0;
};

// Измеритель громкости того, что сейчас играет (монитор вывода через pw-record)
class AudioLevel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(double bass READ bass NOTIFY levelChanged)
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
public:
    TESSERA_SINGLETON(AudioLevel)
    AudioLevel();
    ~AudioLevel() override;
    double level() const { return m_meter.level(); }
    double bass() const { return m_meter.bass(); }
    bool available() const { return !m_program.isEmpty(); }
    bool running() const { return m_proc && m_proc->state() != QProcess::NotRunning; }
    bool active() const { return m_active; }
    void setActive(bool a);

signals:
    void levelChanged();
    void beat();
    void runningChanged();
    void activeChanged();

private:
    void start();
    void stop();
    void readData();
    void onFinished();
    void decayStep();
    void publish();
    QString m_program;
    QProcess *m_proc = nullptr;
    LevelMeter m_meter;
    QByteArray m_pending;
    QTimer m_decay;
    QElapsedTimer m_sinceEmit, m_sinceStart;
    bool m_active = false, m_hadStart = false;
};
