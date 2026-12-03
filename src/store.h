#pragma once
#include <QObject>
#include <QTimer>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// Раскладка плиток и настройки: ~/.config/tessera/layout.json
class Store : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(bool firstRun READ firstRun CONSTANT)
    Q_PROPERTY(QString path READ path CONSTANT)
public:
    TESSERA_SINGLETON(Store)
    Store();
    QVariantList groups() const { return m_groups; }
    QVariantMap settings() const { return m_settings; }
    bool firstRun() const { return m_firstRun; }
    QString path() const { return m_path; }

    Q_INVOKABLE void setGroups(const QVariantList &groups);
    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback = {}) const;
    Q_INVOKABLE void flush();

signals:
    void groupsChanged();
    void settingsChanged();

private:
    void load();
    QString m_path;
    QVariantList m_groups;
    QVariantMap m_settings;
    bool m_firstRun = true;
    QTimer m_save;
};
