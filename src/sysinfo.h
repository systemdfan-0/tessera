#pragma once
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// Нагрузка, память, батарея, пользователь — для живых плиток
class SysInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(double cpu READ cpu NOTIFY updated)
    Q_PROPERTY(double mem READ mem NOTIFY updated)
    Q_PROPERTY(QString memText READ memText NOTIFY updated)
    Q_PROPERTY(QString uptimeText READ uptimeText NOTIFY updated)
    Q_PROPERTY(int battery READ battery NOTIFY updated)
    Q_PROPERTY(bool charging READ charging NOTIFY updated)
    Q_PROPERTY(QString userName READ userName CONSTANT)
    Q_PROPERTY(QString login READ login CONSTANT)
    Q_PROPERTY(QString hostName READ hostName CONSTANT)
    Q_PROPERTY(QString avatar READ avatar CONSTANT)
    Q_PROPERTY(QString cpuModel READ cpuModel CONSTANT)
    Q_PROPERTY(QString osName READ osName CONSTANT)
    Q_PROPERTY(QString kernelVersion READ kernelVersion CONSTANT)
    Q_PROPERTY(QString gpuModel READ gpuModel CONSTANT)
public:
    TESSERA_SINGLETON(SysInfo)
    SysInfo();
    bool active() const { return m_timer.isActive(); }
    void setActive(bool a);
    double cpu() const { return m_cpu; }
    double mem() const { return m_mem; }
    QString memText() const { return m_memText; }
    QString uptimeText() const { return m_uptime; }
    int battery() const { return m_battery; }
    bool charging() const { return m_charging; }
    QString userName() const { return m_userName; }
    QString login() const { return m_login; }
    QString hostName() const { return m_host; }
    QString avatar() const { return m_avatar; }
    QString cpuModel() const { return m_cpuModel; }
    QString osName() const { return m_osName; }
    QString kernelVersion() const { return m_kernelVersion; }
    QString gpuModel() const { return m_gpuModel; }
    Q_INVOKABLE QStringList pictures(int max) const;
    // Оставить из списка только существующие файлы (URL или локальные пути).
    Q_INVOKABLE QStringList existingFiles(const QStringList &files) const;

signals:
    void activeChanged();
    void updated();

private:
    void poll();
    QTimer m_timer;
    quint64 m_lastIdle = 0, m_lastTotal = 0;
    double m_cpu = 0, m_mem = 0;
    QString m_memText, m_uptime, m_userName, m_login, m_host, m_avatar, m_cpuModel;
    QString m_osName, m_kernelVersion, m_gpuModel;
    int m_battery = -1;
    bool m_charging = false;
};
