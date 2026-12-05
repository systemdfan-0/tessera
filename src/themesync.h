#pragma once
#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include "singleton.h"

// Синхронизация темы GTK/libadwaita с цветами и курсором Tessera в сеансе Tessera.
// Работает только при XDG_CURRENT_DESKTOP=Tessera, никогда не трогает настройки других DE.
class ThemeSync : public QObject
{
    Q_OBJECT

public:
    TESSERA_SINGLETON(ThemeSync)
    explicit ThemeSync(QObject *parent = nullptr);

    Q_INVOKABLE void sync(bool enabled,
                          const QColor &accent,
                          const QColor &bg,
                          const QString &cursorTheme = QString(),
                          int cursorSize = 24);

    // Чистые функции для модульных тестов
    static QString nearestAdwaitaAccent(const QColor &color);
    static QString resolveGtkTheme(const QStringList &themeDirs = {});
    static QString renderGtk3MetroCss(const QColor &accent, const QColor &bg);
    static QString upsertGtkCssBlock(const QString &existingCss, const QString &metroBlock);
    static QString removeGtkCssBlock(const QString &existingCss);
    static bool syncGtk3CssFile(const QString &gtkCssPath,
                                bool enabled,
                                const QColor &accent,
                                const QColor &bg);
};
