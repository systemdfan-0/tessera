#pragma once
#include <QColor>
#include <QHash>
#include <QObject>
#include <QQuickImageProvider>
#include <QtQml/qqmlregistration.h>
#include "singleton.h"

// image://icon/<имя иконки или путь> — иконки темы через QIcon
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};

// Цвет плитки из иконки приложения: как в Windows 8.1 для обычных программ
class Icons : public QObject
{
    Q_OBJECT
public:
    TESSERA_SINGLETON(Icons)
    Q_INVOKABLE QColor tileColor(const QString &iconName);
    static void setupTheme();

private:
    QHash<QString, QColor> m_cache;
};
