#pragma once
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// Запуск приложений, папок и команд питания
class Launcher : public QObject
{
    Q_OBJECT
public:
    TESSERA_SINGLETON(Launcher)
    Q_INVOKABLE bool launch(const QString &appId);
    Q_INVOKABLE bool openPath(const QString &path);
    Q_INVOKABLE bool openTerminal();
    Q_INVOKABLE bool runCommand(const QString &command, bool inTerminal);
    Q_INVOKABLE QString folder(const QString &kind) const; // documents, downloads, pictures, music, videos, home
    Q_INVOKABLE bool power(const QString &action);         // suspend, reboot, poweroff, logout
    Q_INVOKABLE bool dryRun() const { return m_dryRun; }
    void setDryRun(bool d) { m_dryRun = d; }

signals:
    void launched(const QString &appId);

private:
    static QStringList expandExec(const QString &exec, const QString &name, const QString &icon, const QString &file);
    static bool start(const QStringList &argv, const QString &dir);
    static QStringList terminal();
    bool m_dryRun = false;
};
