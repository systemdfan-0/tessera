#pragma once
#include <QLocalServer>
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"
#include "uiscale.h"

// Один экземпляр оболочки. Повторный запуск `tessera-shell` (например, по клавише Super) показывает или прячет Пуск.
class Shell : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool windowed READ windowed CONSTANT)
    Q_PROPERTY(bool taskbarFlag READ taskbarFlag CONSTANT)
    Q_PROPERTY(QString startView READ startView CONSTANT)
public:
    TESSERA_SINGLETON(Shell)
    static QString socketName();
    // true — мы первый экземпляр; false — команда отправлена работающей оболочке
    bool listenOrForward(const QString &command);
    QString version() const { return QStringLiteral(TESSERA_VERSION); }
    bool windowed() const { return m_windowed; }
    void setWindowed(bool w) { m_windowed = w; }
    bool taskbarFlag() const { return m_taskbarFlag; }
    void setTaskbarFlag(bool t) { m_taskbarFlag = t; }
    QString startView() const { return m_startView; }
    void setStartView(const QString &v) { m_startView = v; }
    Q_INVOKABLE void toggle() { emit toggleRequested(); }
    Q_INVOKABLE void show() { emit showRequested(); }
    Q_INVOKABLE void openSettings() { emit settingsRequested(); }
    Q_INVOKABLE void openPcSettings() { emit pcSettingsRequested(QString()); }
    Q_INVOKABLE void openCharms() { emit charmsRequested(); }
    Q_INVOKABLE void openNotifications() { emit notificationsRequested(); }
    Q_INVOKABLE void quit();
    // Масштаб интерфейса для экрана: logicalDpi = Screen.pixelDensity * 25.4,
    // logicalHeight — высота окна; setting — Store.settings.uiScale ("auto"/"110").
    Q_INVOKABLE qreal uiScale(qreal logicalDpi, qreal logicalHeight, const QString &setting) const
    { return UiScale::resolve(setting, logicalDpi, logicalHeight); }
    Q_INVOKABLE qreal autoUiScale(qreal logicalDpi, qreal logicalHeight) const
    { return UiScale::automatic(logicalDpi, logicalHeight); }

signals:
    void toggleRequested();
    void showRequested();
    void hideRequested();
    void settingsRequested();
    void pcSettingsRequested(const QString &category);
    void charmsRequested();
    void glanceRequested();
    void switcherRequested();
    void searchRequested();
    void clipboardRequested();
    void notificationsRequested();
    void wallpaperRequested(const QString &path);
    void layoutNextRequested();
    // Клавиши мультимедиа в сеансе: значение меняет QuickSettings, OSD — Main.qml.
    void volumeUpRequested();
    void volumeDownRequested();
    void muteRequested();
    void micMuteRequested();
    void brightnessUpRequested();
    void brightnessDownRequested();

private:
    QLocalServer m_server;
    bool m_windowed = false;
    bool m_taskbarFlag = false;
    QString m_startView = "start";
};
