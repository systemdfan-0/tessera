#pragma once
#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <memory>

#include "singleton.h"

class ClipboardBackend;
class ClipboardExtBackend;
class ClipboardExtDevice;
class ClipboardWlrBackend;
class ClipboardWlrDevice;
class QQuickImageProvider;

// История буфера обмена через ext-data-control-v1 (или wlr-data-control-unstable-v1).
// В памяти живёт до 50 последних текстов и картинок; на диск попадают только
// закреплённые записи (~/.local/share/tessera/clipboard-pinned.json).
class Clipboard : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    enum Roles {
        KeyRole = Qt::UserRole + 1,
        KindRole,
        TextRole,
        ImageUrlRole,
        PinnedRole,
        CreatedRole
    };

    static constexpr int MaxEntries = 50;
    static constexpr int MaxImageBytes = 8 * 1024 * 1024;
    static constexpr int MaxTextBytes = 8 * 1024 * 1024;
    static constexpr const char *MarkerMime = "application/x-tessera-clipboard";

    TESSERA_SINGLETON(Clipboard)
    explicit Clipboard(QObject *parent = nullptr);
    ~Clipboard() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool enabled() const { return m_enabled; }
    bool available() const { return m_available; }

    // Чистые вспомогательные функции — их проверяют модульные тесты
    static bool isSensitiveMimeList(const QStringList &mimeTypes);
    static bool isTextMime(const QString &mimeType);
    static bool isImageMime(const QString &mimeType);
    static QString preferredMime(const QStringList &mimeTypes);
    static QString dataDir();

    // Добавление из backend'а (и из тестов)
    void addText(const QString &text);
    bool addImage(const QByteArray &png);

    Q_INVOKABLE void togglePin(int index);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE bool copyToSelection(int index);

    QQuickImageProvider *createImageProvider();
    QImage imageForKey(quint64 key) const;

    // Для тестов: позволяет заново прочитать закреплённые записи с диска.
    void reloadPinnedForTest();

signals:
    void countChanged();
    void enabledChanged();
    void availableChanged();
    void changed();

private:
    friend class ClipboardBackend;
    friend class ClipboardExtBackend;
    friend class ClipboardExtDevice;
    friend class ClipboardWlrBackend;
    friend class ClipboardWlrDevice;

    struct Entry {
        quint64 key = 0;
        bool image = false;
        QString text;
        QByteArray imageData;
        bool pinned = false;
        QString savedFile;
        qint64 created = 0;
    };

    void startBackend();
    void syncEnabled();
    void setAvailable(bool available);
    bool insertEntry(const Entry &entry);
    void removeEntryAt(int row, bool deletePinnedFile);
    void loadPinned();
    bool savePinned();
    QString pinnedJsonPath() const;
    QString pinnedImageName(quint64 key) const;
    void captureOffer(const QStringList &mimeTypes,
                      const std::function<void(const QString &mime, int fd)> &receive);
    void readOfferData(int fd, bool image, quint64 generation);
    void setBackend(std::unique_ptr<ClipboardBackend> backend);

    QList<Entry> m_entries;
    QHash<quint64, QImage> m_images;
    quint64 m_nextKey = 1;
    quint64 m_captureGeneration = 0;
    bool m_enabled = true;
    bool m_available = false;
    std::unique_ptr<ClipboardBackend> m_backend;
    mutable QMutex m_mutex;
};
