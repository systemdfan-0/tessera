#pragma once
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "singleton.h"

// Настройки экранов: разрешение, частота обновления, масштаб и ориентация.
// Источник данных — `wlr-randr --json` (необязательная зависимость). Команды
// выполняются асинхронно, чтобы не блокировать GUI-поток. После применения
// запускается 15-секундный обратный отсчёт: если пользователь не подтвердил
// режим, возвращается прежнее состояние. В конфиг Wayfire пишется только keep().
class Displays : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool pendingRevert READ pendingRevert NOTIFY changed)
    Q_PROPERTY(int revertSecondsLeft READ revertSecondsLeft NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    TESSERA_SINGLETON(Displays)
    explicit Displays(QObject *parent = nullptr);
    ~Displays() override;

    QVariantList outputs() const { return m_outputs; }
    bool available() const { return m_available; }
    bool busy() const { return m_busy; }
    bool pendingRevert() const { return m_pendingRevert; }
    int revertSecondsLeft() const { return m_revertSecondsLeft; }
    QString error() const { return m_error; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void apply(const QString &name, int width, int height,
                           double refreshHz, double scale, const QString &transform);
    Q_INVOKABLE void keep();
    Q_INVOKABLE void revert();
    Q_INVOKABLE QString refreshLabel(double hz) const { return formatRefresh(hz); }

    // Чистые функции для модульных тестов.
    static QVariantList parseOutputs(const QByteArray &json, bool *ok = nullptr);
    static QVariantList normalizeModes(const QVariantList &modes);
    static QString formatRefresh(double hz);
    static int refreshMilliHz(double hz);
    static QString modeArgument(int width, int height, double refreshHz);
    // wlr-randr называет отражённые повороты через дефис (flipped-90),
    // Wayfire — через подчёркивание (90_flipped).
    static QString wayfireTransform(const QString &wlrTransform);
    static QString wlrTransform(const QString &wayfireTransform);
    static QString updateWayfireOutputSection(const QString &existingIni,
                                              const QString &outputName,
                                              int width, int height,
                                              double refreshHz, double scale,
                                              const QString &transform);

signals:
    void changed();

private:
    enum class Action { None, Refresh, Apply, Revert };

    void startRefresh();
    void startApplyCommand(const QStringList &args);
    void startProcess(const QStringList &args, Action action);
    void finishProcess(QProcess *process, int exitCode, QProcess::ExitStatus status,
                       const QString &startError = QString());
    void handleResult(Action action, int exitCode, QProcess::ExitStatus status,
                      const QByteArray &out, const QByteArray &err,
                      const QString &startError);
    void startRevertCountdown();
    void stopRevertCountdown();
    void startRevertCommand();
    void clearSavedState();
    QVariantMap findOutput(const QString &name) const;

    QVariantList m_outputs;
    bool m_available = false;
    bool m_busy = false;
    bool m_pendingRevert = false;
    int m_revertSecondsLeft = 0;
    QString m_error;

    Action m_action = Action::None;
    QProcess *m_process = nullptr;
    bool m_refreshQueued = false;
    bool m_revertQueued = false;

    QTimer m_revertTimer;
    QString m_savedName;
    QVariantMap m_savedState;
    QVariantMap m_appliedState;
};
