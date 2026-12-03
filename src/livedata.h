#pragma once
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QVariantMap>
#include "singleton.h"

// Данные для живых плиток приложений: недавние файлы и игры Steam
class LiveData : public QObject
{
    Q_OBJECT
public:
    TESSERA_SINGLETON(LiveData)
    // последний файл, открытый этим приложением (recently-used.xbel)
    Q_INVOKABLE QVariantMap recentFor(const QString &appId);
    // ярлык игры Steam (steam://rungameid/N): название и обложки
    Q_INVOKABLE QVariantMap steamGame(const QString &appId);
    // последняя запущенная игра Steam
    Q_INVOKABLE QVariantMap steamLast();

private:
    void loadRecent();
    QString steamRoot() const;
    QVariantMap gameInfo(const QString &gameId);
    QHash<QString, QVariantMap> m_recent; // ключ: имя программы в нижнем регистре
    QDateTime m_recentStamp;
    QHash<QString, QVariantMap> m_games;
    QVariantMap m_last;
    QDateTime m_lastChecked;
};
