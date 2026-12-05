#include "store.h"
#include <QJSValue>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

Store::Store()
{
    const QString env = qEnvironmentVariable("TESSERA_CONFIG");
    m_path = env.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/tessera-shell/layout.json" : env;
    m_save.setSingleShot(true);
    m_save.setInterval(400);
    connect(&m_save, &QTimer::timeout, this, &Store::flush);
    load();
}

void Store::load()
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (o.isEmpty()) return;
    m_groups = o.value("groups").toArray().toVariantList();
    m_settings = o.value("settings").toObject().toVariantMap();
    m_firstRun = m_groups.isEmpty();
}

void Store::setGroups(const QVariantList &groups)
{
    m_groups = groups;
    m_firstRun = false;
    emit groupsChanged();
    m_save.start();
}

void Store::set(const QString &key, const QVariant &raw)
{
    // Массивы и объекты из QML приходят как QJSValue — переводим в обычные списки для JSON
    const QVariant value = raw.metaType() == QMetaType::fromType<QJSValue>() ? raw.value<QJSValue>().toVariant() : raw;
    if (m_settings.value(key) == value) return;
    m_settings.insert(key, value);
    emit settingsChanged();
    m_save.start();
}

QVariant Store::value(const QString &key, const QVariant &fallback) const { return m_settings.value(key, fallback); }

void Store::flush()
{
    m_save.stop();
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly)) return;
    QJsonObject o;
    o.insert("version", 1);
    o.insert("groups", QJsonValue::fromVariant(m_groups));
    o.insert("settings", QJsonValue::fromVariant(m_settings));
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    f.commit();
}
