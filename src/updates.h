#pragma once
#include <QDateTime>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// Проверка обновлений пакетов (pacman / dnf / apt) без root и без блокировки GUI
class Updates : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString backend READ backend NOTIFY changed)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QStringList packages READ packages NOTIFY changed)
    Q_PROPERTY(QDateTime lastChecked READ lastChecked NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
public:
    TESSERA_SINGLETON(Updates)
    Updates();
    bool available() const { return m_available; }
    QString backend() const { return m_backend; }
    bool checking() const { return m_checking; }
    int count() const { return m_count; }
    QStringList packages() const { return m_packages; }
    QDateTime lastChecked() const { return m_lastChecked; }
    QString error() const { return m_error; }
    bool active() const { return m_active; }
    void setActive(bool a);
    Q_INVOKABLE void refresh();

    // Чистые разборщики: возвращают имена всех обновляемых пакетов
    static QStringList parsePacman(const QString &out);
    static QStringList parseDnf(const QString &out);
    static QStringList parseApt(const QString &out);

signals:
    void changed();
    void activeChanged();

private:
    void finish(int exitCode, QProcess::ExitStatus st);
    void fail(const QString &msg);
    QString m_backend, m_error;
    QString m_program;
    QStringList m_args;
    bool m_available = false, m_checking = false, m_active = false;
    int m_count = -1;
    QStringList m_packages;
    QDateTime m_lastChecked;
    QTimer m_periodic, m_first, m_kill;
    QProcess *m_proc = nullptr;
};
