#pragma once
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include "singleton.h"

// XDG Autostart (спецификация freedesktop.org): читает *.desktop из
// $XDG_CONFIG_HOME/autostart и $XDG_CONFIG_DIRS/autostart, пользовательские
// файлы с тем же именем важнее системных. Запускается один раз за сеанс.
class Autostart : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)

public:
    TESSERA_SINGLETON(Autostart)
    explicit Autostart(QObject *parent = nullptr);

    // Все найденные записи с полем enabled (удобно для будущих настроек).
    QVariantList entries() const { return m_entries; }

    // Список для будущего приложения настроек (#19): те же данные, что в QML-свойстве.
    Q_INVOKABLE QVariantList list() const { return m_entries; }

    // Запускает включённые записи один раз за сеанс. Маркер лежит в
    // $XDG_RUNTIME_DIR/tessera/, поэтому перезапуск оболочки не плодит окна.
    bool runOnce();

    // Чистые функции, покрытые модульными тестами.
    static QVariantMap parseDesktopEntry(const QString &text, const QString &fileName = QString());
    static QStringList splitList(const QString &value);
    static QStringList desktopNames(const QString &xdgCurrentDesktop);
    static bool shownIn(const QVariantMap &entry, const QStringList &desktops);
    static bool isEnabledEntry(const QVariantMap &entry, const QStringList &desktops);
    static bool tryExecSatisfied(const QString &tryExec);
    static QStringList execArguments(const QVariantMap &entry);
    static QString markerFileName(const QString &sessionId);
    static QVariantList mergeEntries(const QVariantList &systemEntries,
                                     const QVariantList &userEntries);
    static QStringList systemAutostartDirs();
    static QString userAutostartDir();

signals:
    void changed();

private:
    static QVariantList loadDir(const QString &dir);
    void reload(const QStringList &desktops);

    QVariantList m_entries;
};
