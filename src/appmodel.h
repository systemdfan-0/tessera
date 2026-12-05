#pragma once
#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QHash>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <QQmlEngine>
#include "singleton.h"

struct AppEntry {
    QString id;        // имя .desktop-файла без расширения
    QString name;
    QString genericName;
    QString comment;
    QString icon;
    QString exec;
    QString path;      // рабочая папка (Path=)
    QString file;      // полный путь к .desktop
    QStringList keywords;
    QStringList categories;
    QStringList mimeTypes;
    bool terminal = false;
};

// Список установленных приложений из .desktop-файлов (спецификация freedesktop).
class AppModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { IdRole = Qt::UserRole + 1, NameRole, IconRole, CommentRole, LetterRole, TerminalRole };
    TESSERA_SINGLETON(AppModel)
    explicit AppModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE bool has(const QString &id) const;
    Q_INVOKABLE QVariantMap get(const QString &id) const;
    Q_INVOKABLE QString firstOf(const QStringList &ids) const;
    Q_INVOKABLE QStringList search(const QString &query) const;
    Q_INVOKABLE QStringList byCategory(const QString &category, int max) const;
    Q_INVOKABLE QVariantList all() const;
    Q_INVOKABLE QVariantList appsByMimeType(const QString &mime) const;
    Q_INVOKABLE QString idForDesktopFile(const QString &basename) const;
    Q_INVOKABLE void reload();

    const AppEntry *entry(const QString &id) const;

signals:
    void countChanged();
    void reloaded();

private:
    static QStringList applicationDirs();
    bool parse(const QString &file, const QString &id, AppEntry &out) const;

    QList<AppEntry> m_apps;
    QHash<QString, int> m_index;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QStringList m_langKeys;
    QStringList m_desktops;
};
