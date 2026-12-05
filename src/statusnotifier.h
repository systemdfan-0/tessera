#pragma once
#include <QAbstractListModel>
#include <QByteArray>
#include <QDBusAbstractAdaptor>
#include <QDBusArgument>
#include <QDBusContext>
#include <QDBusMessage>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QQuickImageProvider>
#include <QSet>
#include <QString>
#include <QStringList>
#include "singleton.h"

class QDBusServiceWatcher;
class StatusNotifierWatcherAdaptor;

struct SniPixmap {
    int width = 0;
    int height = 0;
    QByteArray data;
};
using SniPixmapList = QList<SniPixmap>;

struct SniToolTip {
    QString iconName;
    SniPixmapList iconPixmap;
    QString title;
    QString description;
};

Q_DECLARE_METATYPE(SniPixmap)
Q_DECLARE_METATYPE(SniPixmapList)
Q_DECLARE_METATYPE(SniToolTip)

const QDBusArgument &operator>>(const QDBusArgument &arg, SniPixmap &pix);
QDBusArgument &operator<<(QDBusArgument &arg, const SniPixmap &pix);
const QDBusArgument &operator>>(const QDBusArgument &arg, SniToolTip &tip);
QDBusArgument &operator<<(QDBusArgument &arg, const SniToolTip &tip);

// Системный трей StatusNotifierItem (SNI): реализует org.kde.StatusNotifierWatcher
// и подключается как StatusNotifierHost к внешнему watcher-у при его наличии.
class StatusNotifier : public QAbstractListModel, protected QDBusContext
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        ServiceKeyRole = Qt::UserRole + 1,
        IdRole,
        TitleRole,
        StatusRole,
        IconSourceRole,
        ToolTipRole
    };

    struct ServiceTarget {
        QString service;
        QString path;
        QString key() const { return service + path; }
    };

    TESSERA_SINGLETON(StatusNotifier)
    explicit StatusNotifier(QObject *parent = nullptr);
    ~StatusNotifier() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool active() const { return m_active; }
    QStringList registeredItems() const;
    bool isHostRegistered() const { return m_hostRegistered; }

    // Регистрация StatusNotifierWatcher / StatusNotifierHost на сессионной шине D-Bus
    bool startService();

    Q_INVOKABLE void activate(int index, int x = 0, int y = 0);
    Q_INVOKABLE void secondaryActivate(int index, int x = 0, int y = 0);
    Q_INVOKABLE void contextMenu(int index, int x = 0, int y = 0);

    QImage imageForKey(const QString &key) const;

    // Обработчики для D-Bus-адаптера watcher
    void registerItemFromDbus(const QString &serviceOrPath, const QString &callerService);
    void registerHostFromDbus(const QString &service);

    // Чистые функции и хелперы для модульных тестов
    static ServiceTarget parseServiceAndPath(const QString &raw, const QString &callerService = QString());
    static QImage decodeArgbPixmap(int w, int h, const QByteArray &networkArgb);
    void upsertSyntheticForTest(const QString &serviceKey,
                                const QString &itemId,
                                const QString &title,
                                const QString &status,
                                const QString &iconName,
                                const QImage &pixmap = QImage());
    void removeSyntheticForTest(const QString &serviceKey);
    void clearForTest();

signals:
    void activeChanged();
    void countChanged();

private slots:
    void onExternalItemRegistered(const QString &service);
    void onExternalItemUnregistered(const QString &service);
    void onServiceOwnerChanged(const QString &serviceName, const QString &oldOwner, const QString &newOwner);
    void onItemSignal();

private:
    struct Entry {
        QString key;
        QString service;
        QString path;
        QString itemId;
        QString title;
        QString status = QStringLiteral("Active");
        QString iconName;
        QString tooltip;
        QImage pixmap;
        int revision = 1;
    };

    int indexOfKey(const QString &key) const;
    void addOrRefreshTarget(const ServiceTarget &target);
    void fetchItemProperties(const ServiceTarget &target);
    void removeByService(const QString &service);
    void removeByKey(const QString &key);
    void disconnectItemSignals(const QString &service, const QString &path);
    void syncWatcherItems(const QString &watcherService);
    void callItemMethod(int index, const QString &method, int x, int y);
    void becomeWatcher(bool inTesseraSession);
    void becomeHost();

    mutable QMutex m_imgMutex;
    QList<Entry> m_entries;
    QSet<QString> m_liveKeys;      // ключи, для которых ждём/держим элемент
    QSet<QString> m_connectedKeys; // ключи с подписанными NewIcon/NewTitle/...
    bool m_active = false;
    bool m_ownsWatcher = false;
    bool m_hostRegistered = true;
    bool m_hostStarted = false;
    StatusNotifierWatcherAdaptor *m_adaptor = nullptr;
    QDBusServiceWatcher *m_busWatcher = nullptr;
};

class StatusNotifierImageProvider : public QQuickImageProvider
{
public:
    explicit StatusNotifierImageProvider(StatusNotifier *owner);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    StatusNotifier *m_owner;
};

class StatusNotifierWatcherAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ RegisteredStatusNotifierItems)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ IsStatusNotifierHostRegistered)
    Q_PROPERTY(int ProtocolVersion READ ProtocolVersion)

public:
    explicit StatusNotifierWatcherAdaptor(StatusNotifier *owner);

    QStringList RegisteredStatusNotifierItems() const;
    bool IsStatusNotifierHostRegistered() const;
    int ProtocolVersion() const { return 0; }

public slots:
    void RegisterStatusNotifierItem(const QString &service, const QDBusMessage &message);
    void RegisterStatusNotifierHost(const QString &service);

signals:
    void StatusNotifierItemRegistered(const QString &service);
    void StatusNotifierItemUnregistered(const QString &service);
    void StatusNotifierHostRegistered();

private:
    StatusNotifier *m_owner;
};
