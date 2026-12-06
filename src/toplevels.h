#pragma once
#include <QAbstractListModel>
#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include "singleton.h"

class ToplevelHandle;
class ToplevelManager;

// Список открытых окон через Wayland-протокол wlr-foreign-toplevel-management-unstable-v1.
// Работает только на Wayland-композиторе с поддержкой протокола (labwc и др.); в иных средах пуст.
class Toplevels : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool hasLayerShell READ hasLayerShell CONSTANT)
    Q_PROPERTY(bool inTesseraSession READ inTesseraSession CONSTANT)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        AppIdRole,
        IconNameRole,
        ActiveRole,
        MinimizedRole,
        MaximizedRole,
        FullscreenRole
    };

    struct StateFlags {
        bool maximized = false;
        bool minimized = false;
        bool active = false;
        bool fullscreen = false;
    };

    TESSERA_SINGLETON(Toplevels)
    explicit Toplevels(QObject *parent = nullptr);
    ~Toplevels() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool available() const { return m_available; }
    bool hasLayerShell() const;
    bool inTesseraSession() const;

    Q_INVOKABLE void activate(int index);
    Q_INVOKABLE void toggleMinimize(int index);
    Q_INVOKABLE void toggleMaximize(int index);
    Q_INVOKABLE void close(int index);
    Q_INVOKABLE void configureTaskbarWindow(QObject *window, int height);
    Q_INVOKABLE void configureWallpaperWindow(QObject *window, QObject *screen = nullptr);
    Q_INVOKABLE void configurePopoverWindow(QObject *window, int rightMargin, int bottomMargin);
    // Центр уведомлений: правая боковая панель на всю высоту над панелью задач.
    Q_INVOKABLE void configureNotificationCenterWindow(QObject *window, int bottomMargin);
    Q_INVOKABLE void configureOsdWindow(QObject *window, int leftMargin, int bottomMargin);

    // Чистые вспомогательные функции и методы для модульных тестов
    static bool isTesseraSession(const QString &xdgCurrentDesktop);
    static bool isOwnWindow(const QString &appId);
    static QString resolveIconName(const QString &appId);
    static StateFlags decodeStates(const QByteArray &raw);

    void upsertSyntheticForTest(quint64 windowId, const QString &title, const QString &appId, StateFlags flags);
    void removeSyntheticForTest(quint64 windowId);
    void clearForTest();

signals:
    void countChanged();
    void availableChanged();
    void toplevelAdded(const QString &appId, const QString &title);

private:
    friend class ToplevelManager;
    friend class ToplevelHandle;

    struct Entry {
        quint64 id = 0;
        QString title;
        QString appId;
        QString iconName;
        StateFlags flags;
        ToplevelHandle *handle = nullptr;
    };

    int indexOfId(quint64 id) const;
    void commitHandle(ToplevelHandle *handle);
    void removeHandle(ToplevelHandle *handle);
    void setAvailable(bool avail);

    QList<Entry> m_entries;
    quint64 m_nextId = 1;
    bool m_available = false;
    ToplevelManager *m_manager = nullptr;
};
