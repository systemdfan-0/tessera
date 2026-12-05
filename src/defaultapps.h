#pragma once
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// Приложения по умолчанию (xdg-mime): браузер, файловый менеджер, почта и т.д.
// Читает текущее значение через `xdg-mime query default`, выбирает из приложений
// (AppModel), чей .desktop-файл перечисляет нужный MIME-тип, и записывает через
// `xdg-mime default <файл> <mime>`.
class DefaultApps : public QObject
{
    Q_OBJECT
public:
    TESSERA_SINGLETON(DefaultApps)
    explicit DefaultApps(QObject *parent = nullptr);

    Q_INVOKABLE QStringList categories() const;         // id категорий
    Q_INVOKABLE QString mimeFor(const QString &category) const; // MIME-тип категории
    Q_INVOKABLE QString current(const QString &category) const; // текущий appId ("" если нет)
    Q_INVOKABLE QVariantList handlers(const QString &category) const; // [{appId,name,iconName}]
    Q_INVOKABLE bool set(const QString &category, const QString &appId);
    Q_INVOKABLE void refresh();

    // Чистые функции для модульных тестов
    static QStringList defaultCategories();
    static QString mimeForCategory(const QString &category);
    // "firefox.desktop\n" -> "firefox"; "No default" / "" -> ""
    static QString normalizeDefault(const QString &xdgOutput);

signals:
    void changed();

private:
    QString queryDefault(const QString &mime) const;
    mutable QHash<QString, QString> m_cache;
};
