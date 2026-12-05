#include "clipboard.h"
#include "store.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QQuickImageProvider>
#include <QSaveFile>
#include <QSize>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTimer>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <qguiapplication_platform.h>
#include <wayland-client.h>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <unistd.h>
#include <utility>

#include "qwayland-ext-data-control-v1.h"
#include "qwayland-wlr-data-control-unstable-v1.h"

class ClipboardBackend
{
public:
    virtual ~ClipboardBackend() = default;
    virtual bool setSelection(const QByteArray &data, const QStringList &mimeTypes) = 0;
};

namespace {

wl_seat *currentWaylandSeat()
{
    if (!qGuiApp) return nullptr;
    if (auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        if (wl_seat *seat = wl->seat()) return seat;
        return wl->lastInputSeat();
    }
    return nullptr;
}

bool isWaylandPlatform()
{
    return QGuiApplication::platformName().contains(QLatin1String("wayland"), Qt::CaseInsensitive);
}

void writeAll(int fd, const QByteArray &data)
{
    const char *p = data.constData();
    qint64 left = data.size();
    while (left > 0) {
        const ssize_t n = ::write(fd, p, static_cast<size_t>(left));
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        p += n;
        left -= n;
    }
}

struct GlobalProbe {
    QStringList interfaces;
};

void probeGlobal(void *data, wl_registry *, uint32_t, const char *interface, uint32_t)
{
    auto *probe = static_cast<GlobalProbe *>(data);
    if (!probe || !interface) return;
    const QString name = QString::fromLatin1(interface);
    if (name == QLatin1String("ext_data_control_manager_v1")
        || name == QLatin1String("zwlr_data_control_manager_v1")) {
        probe->interfaces.append(name);
    }
}

void probeGlobalRemove(void *, wl_registry *, uint32_t) {}

QStringList dataControlGlobals()
{
    QStringList found;
    if (!qGuiApp) return found;
    auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wl || !wl->display()) return found;

    wl_registry *registry = wl_display_get_registry(wl->display());
    if (!registry) return found;
    GlobalProbe probe;
    const wl_registry_listener listener = { probeGlobal, probeGlobalRemove };
    wl_registry_add_listener(registry, &listener, &probe);
    wl_display_roundtrip(wl->display());
    wl_registry_destroy(registry);
    return probe.interfaces;
}

} // namespace

// ---------------------------------------------------------------------------
// ext-data-control-v1 (предпочтительный протокол: Wayfire 0.11 / labwc 0.20)

class ClipboardExtOffer : public QtWayland::ext_data_control_offer_v1
{
public:
    explicit ClipboardExtOffer(::ext_data_control_offer_v1 *object)
        : ext_data_control_offer_v1(object)
    {
    }

    QStringList mimes;

protected:
    void ext_data_control_offer_v1_offer(const QString &mimeType) override
    {
        if (!mimes.contains(mimeType)) mimes.append(mimeType);
    }
};

class ClipboardExtSource : public QtWayland::ext_data_control_source_v1
{
public:
    ClipboardExtSource(::ext_data_control_source_v1 *object, QByteArray data,
                       std::function<void(ClipboardExtSource *)> onCancelled)
        : ext_data_control_source_v1(object)
        , m_data(std::move(data))
        , m_onCancelled(std::move(onCancelled))
    {
    }

    ~ClipboardExtSource() override
    {
        // После cancelled сервер уже уничтожил объект — destroy() отправил бы
        // запрос на несуществующий resource.
        if (isInitialized() && !m_cancelled) destroy();
    }

protected:
    void ext_data_control_source_v1_send(const QString &mimeType, int32_t fd) override
    {
        Q_UNUSED(mimeType);
        writeAll(fd, m_data);
        ::close(fd);
    }

    void ext_data_control_source_v1_cancelled() override
    {
        m_cancelled = true;
        if (m_onCancelled) m_onCancelled(this);
        delete this;
    }

private:
    QByteArray m_data;
    std::function<void(ClipboardExtSource *)> m_onCancelled;
    bool m_cancelled = false;
};

class ClipboardExtBackend;

class ClipboardExtDevice : public QtWayland::ext_data_control_device_v1
{
public:
    ClipboardExtDevice(Clipboard *owner, ClipboardExtBackend *backend,
                       ::ext_data_control_device_v1 *object)
        : ext_data_control_device_v1(object)
        , m_owner(owner)
        , m_backend(backend)
    {
    }

    ~ClipboardExtDevice() override
    {
        delete m_source;
        m_source = nullptr;
        for (ClipboardExtOffer *offer : std::as_const(m_offers)) {
            if (offer->isInitialized()) offer->destroy();
            delete offer;
        }
        m_offers.clear();
        if (isInitialized() && !m_finished) destroy();
    }

    bool setSelection(const QByteArray &data, const QStringList &mimeTypes);

protected:
    void ext_data_control_device_v1_data_offer(::ext_data_control_offer_v1 *id) override
    {
        if (!id) return;
        if (ClipboardExtOffer *old = m_offers.take(id)) {
            old->destroy();
            delete old;
        }
        m_offers.insert(id, new ClipboardExtOffer(id));
    }

    void ext_data_control_device_v1_selection(::ext_data_control_offer_v1 *id) override
    {
        ClipboardExtOffer *next = nullptr;
        if (id) {
            next = m_offers.value(id);
            if (!next) {
                next = new ClipboardExtOffer(id);
                m_offers.insert(id, next);
            }
        }

        // Предыдущее предложение по правилам протокола нужно уничтожить.
        for (auto it = m_offers.begin(); it != m_offers.end();) {
            if (it.value() != next) {
                it.value()->destroy();
                delete it.value();
                it = m_offers.erase(it);
            } else {
                ++it;
            }
        }
        m_current = next;

        if (next && m_owner) {
            const QStringList mimes = next->mimes;
            ClipboardExtOffer *offer = next;
            m_owner->captureOffer(mimes, [offer](const QString &mime, int fd) {
                if (offer->isInitialized()) offer->receive(mime, fd);
            });
        }
    }

    void ext_data_control_device_v1_finished() override
    {
        m_finished = true;
        if (m_owner) m_owner->setAvailable(false);
    }

    void ext_data_control_device_v1_primary_selection(::ext_data_control_offer_v1 *id) override
    {
        // Основной буфер (средняя кнопка мыши) не входит в историю.
        if (!id) return;
        ClipboardExtOffer *offer = m_offers.take(id);
        if (!offer) return;
        if (offer == m_current) {
            m_offers.insert(id, offer);
            return;
        }
        offer->destroy();
        delete offer;
    }

private:
    Clipboard *m_owner;
    ClipboardExtBackend *m_backend;
    QHash<::ext_data_control_offer_v1 *, ClipboardExtOffer *> m_offers;
    ClipboardExtOffer *m_current = nullptr;
    ClipboardExtSource *m_source = nullptr;
    bool m_finished = false;
};

class ClipboardExtBackend
    : public QWaylandClientExtensionTemplate<ClipboardExtBackend>
    , public QtWayland::ext_data_control_manager_v1
    , public ClipboardBackend
{
public:
    explicit ClipboardExtBackend(Clipboard *owner)
        : QWaylandClientExtensionTemplate<ClipboardExtBackend>(1)
        , m_owner(owner)
    {
        connect(this, &QWaylandClientExtension::activeChanged, this, [this] {
            if (isActive()) attachDevice();
            else if (m_owner) m_owner->setAvailable(false);
        });
        QTimer::singleShot(0, this, [this] { if (isActive()) attachDevice(); });
    }

    ~ClipboardExtBackend() override
    {
        delete m_device;
        m_device = nullptr;
        if (isInitialized()) destroy();
    }

    ::ext_data_control_source_v1 *createSource()
    {
        return isActive() ? create_data_source() : nullptr;
    }

    bool setSelection(const QByteArray &data, const QStringList &mimeTypes) override
    {
        return m_device && m_device->setSelection(data, mimeTypes);
    }

private:
    void attachDevice()
    {
        if (m_device || !isActive()) return;
        wl_seat *seat = currentWaylandSeat();
        if (!seat) {
            QTimer::singleShot(100, this, [this] { attachDevice(); });
            return;
        }
        m_device = new ClipboardExtDevice(m_owner, this, get_data_device(seat));
        if (m_owner) m_owner->setAvailable(true);
    }

    Clipboard *m_owner;
    ClipboardExtDevice *m_device = nullptr;
};

bool ClipboardExtDevice::setSelection(const QByteArray &data, const QStringList &mimeTypes)
{
    if (!m_backend) return false;
    ::ext_data_control_source_v1 *raw = m_backend->createSource();
    if (!raw) return false;
    auto *source = new ClipboardExtSource(raw, data, [this](ClipboardExtSource *cancelled) {
        if (m_source == cancelled) m_source = nullptr;
    });
    for (const QString &mime : mimeTypes) source->offer(mime);
    set_selection(source->object());
    m_source = source;
    return true;
}

// ---------------------------------------------------------------------------
// wlr-data-control-unstable-v1 (запасной протокол)

class ClipboardWlrOffer : public QtWayland::zwlr_data_control_offer_v1
{
public:
    explicit ClipboardWlrOffer(::zwlr_data_control_offer_v1 *object)
        : zwlr_data_control_offer_v1(object)
    {
    }

    QStringList mimes;

protected:
    void zwlr_data_control_offer_v1_offer(const QString &mimeType) override
    {
        if (!mimes.contains(mimeType)) mimes.append(mimeType);
    }
};

class ClipboardWlrSource : public QtWayland::zwlr_data_control_source_v1
{
public:
    ClipboardWlrSource(::zwlr_data_control_source_v1 *object, QByteArray data,
                       std::function<void(ClipboardWlrSource *)> onCancelled)
        : zwlr_data_control_source_v1(object)
        , m_data(std::move(data))
        , m_onCancelled(std::move(onCancelled))
    {
    }

    ~ClipboardWlrSource() override
    {
        if (isInitialized() && !m_cancelled) destroy();
    }

protected:
    void zwlr_data_control_source_v1_send(const QString &mimeType, int32_t fd) override
    {
        Q_UNUSED(mimeType);
        writeAll(fd, m_data);
        ::close(fd);
    }

    void zwlr_data_control_source_v1_cancelled() override
    {
        m_cancelled = true;
        if (m_onCancelled) m_onCancelled(this);
        delete this;
    }

private:
    QByteArray m_data;
    std::function<void(ClipboardWlrSource *)> m_onCancelled;
    bool m_cancelled = false;
};

class ClipboardWlrBackend;

class ClipboardWlrDevice : public QtWayland::zwlr_data_control_device_v1
{
public:
    ClipboardWlrDevice(Clipboard *owner, ClipboardWlrBackend *backend,
                       ::zwlr_data_control_device_v1 *object)
        : zwlr_data_control_device_v1(object)
        , m_owner(owner)
        , m_backend(backend)
    {
    }

    ~ClipboardWlrDevice() override
    {
        delete m_source;
        m_source = nullptr;
        for (ClipboardWlrOffer *offer : std::as_const(m_offers)) {
            if (offer->isInitialized()) offer->destroy();
            delete offer;
        }
        m_offers.clear();
        if (isInitialized() && !m_finished) destroy();
    }

    bool setSelection(const QByteArray &data, const QStringList &mimeTypes);

protected:
    void zwlr_data_control_device_v1_data_offer(::zwlr_data_control_offer_v1 *id) override
    {
        if (!id) return;
        if (ClipboardWlrOffer *old = m_offers.take(id)) {
            old->destroy();
            delete old;
        }
        m_offers.insert(id, new ClipboardWlrOffer(id));
    }

    void zwlr_data_control_device_v1_selection(::zwlr_data_control_offer_v1 *id) override
    {
        ClipboardWlrOffer *next = nullptr;
        if (id) {
            next = m_offers.value(id);
            if (!next) {
                next = new ClipboardWlrOffer(id);
                m_offers.insert(id, next);
            }
        }

        for (auto it = m_offers.begin(); it != m_offers.end();) {
            if (it.value() != next) {
                it.value()->destroy();
                delete it.value();
                it = m_offers.erase(it);
            } else {
                ++it;
            }
        }
        m_current = next;

        if (next && m_owner) {
            const QStringList mimes = next->mimes;
            ClipboardWlrOffer *offer = next;
            m_owner->captureOffer(mimes, [offer](const QString &mime, int fd) {
                if (offer->isInitialized()) offer->receive(mime, fd);
            });
        }
    }

    void zwlr_data_control_device_v1_finished() override
    {
        m_finished = true;
        if (m_owner) m_owner->setAvailable(false);
    }

    void zwlr_data_control_device_v1_primary_selection(::zwlr_data_control_offer_v1 *id) override
    {
        if (!id) return;
        ClipboardWlrOffer *offer = m_offers.take(id);
        if (!offer) return;
        if (offer == m_current) {
            m_offers.insert(id, offer);
            return;
        }
        offer->destroy();
        delete offer;
    }

private:
    Clipboard *m_owner;
    ClipboardWlrBackend *m_backend;
    QHash<::zwlr_data_control_offer_v1 *, ClipboardWlrOffer *> m_offers;
    ClipboardWlrOffer *m_current = nullptr;
    ClipboardWlrSource *m_source = nullptr;
    bool m_finished = false;
};

class ClipboardWlrBackend
    : public QWaylandClientExtensionTemplate<ClipboardWlrBackend>
    , public QtWayland::zwlr_data_control_manager_v1
    , public ClipboardBackend
{
public:
    explicit ClipboardWlrBackend(Clipboard *owner)
        : QWaylandClientExtensionTemplate<ClipboardWlrBackend>(2)
        , m_owner(owner)
    {
        connect(this, &QWaylandClientExtension::activeChanged, this, [this] {
            if (isActive()) attachDevice();
            else if (m_owner) m_owner->setAvailable(false);
        });
        QTimer::singleShot(0, this, [this] { if (isActive()) attachDevice(); });
    }

    ~ClipboardWlrBackend() override
    {
        delete m_device;
        m_device = nullptr;
        if (isInitialized()) destroy();
    }

    ::zwlr_data_control_source_v1 *createSource()
    {
        return isActive() ? create_data_source() : nullptr;
    }

    bool setSelection(const QByteArray &data, const QStringList &mimeTypes) override
    {
        return m_device && m_device->setSelection(data, mimeTypes);
    }

private:
    void attachDevice()
    {
        if (m_device || !isActive()) return;
        wl_seat *seat = currentWaylandSeat();
        if (!seat) {
            QTimer::singleShot(100, this, [this] { attachDevice(); });
            return;
        }
        m_device = new ClipboardWlrDevice(m_owner, this, get_data_device(seat));
        if (m_owner) m_owner->setAvailable(true);
    }

    Clipboard *m_owner;
    ClipboardWlrDevice *m_device = nullptr;
};

bool ClipboardWlrDevice::setSelection(const QByteArray &data, const QStringList &mimeTypes)
{
    if (!m_backend) return false;
    ::zwlr_data_control_source_v1 *raw = m_backend->createSource();
    if (!raw) return false;
    auto *source = new ClipboardWlrSource(raw, data, [this](ClipboardWlrSource *cancelled) {
        if (m_source == cancelled) m_source = nullptr;
    });
    for (const QString &mime : mimeTypes) source->offer(mime);
    set_selection(source->object());
    m_source = source;
    return true;
}

// ---------------------------------------------------------------------------
// Провайдер картинок для QML: всё хранится в памяти, на диск не пишется.

namespace {

class ClipboardImageProvider : public QQuickImageProvider
{
public:
    ClipboardImageProvider()
        : QQuickImageProvider(QQuickImageProvider::Image)
    {
    }

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override
    {
        bool ok = false;
        const quint64 key = id.toULongLong(&ok);
        QImage image;
        if (ok) image = Clipboard::instance()->imageForKey(key);
        if (size) *size = image.size();
        if (!image.isNull() && requestedSize.isValid())
            image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        return image;
    }
};

} // namespace

// ---------------------------------------------------------------------------
// Clipboard

Clipboard::Clipboard(QObject *parent)
    : QAbstractListModel(parent)
{
    m_enabled = Store::instance()->value(QStringLiteral("clipboardHistory"), true).toBool();
    if (m_enabled) loadPinned();
    connect(Store::instance(), &Store::settingsChanged, this, &Clipboard::syncEnabled);
    startBackend();
}

Clipboard::~Clipboard() = default;

int Clipboard::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant Clipboard::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) return {};
    const Entry &e = m_entries.at(index.row());
    switch (role) {
    case KeyRole: return QVariant::fromValue<qulonglong>(e.key);
    case KindRole: return e.image ? QStringLiteral("image") : QStringLiteral("text");
    case TextRole: return e.text;
    case ImageUrlRole:
        return e.image ? QStringLiteral("image://clipboard/%1").arg(e.key) : QString();
    case PinnedRole: return e.pinned;
    case CreatedRole: return e.created;
    default: return {};
    }
}

QHash<int, QByteArray> Clipboard::roleNames() const
{
    return {
        { KeyRole, "key" },
        { KindRole, "kind" },
        { TextRole, "text" },
        { ImageUrlRole, "imageUrl" },
        { PinnedRole, "pinned" },
        { CreatedRole, "created" }
    };
}

bool Clipboard::isTextMime(const QString &mimeType)
{
    const QString base = mimeType.trimmed().section(QLatin1Char(';'), 0, 0).toLower();
    return base == QLatin1String("text/plain") || base == QLatin1String("utf8_string");
}

bool Clipboard::isImageMime(const QString &mimeType)
{
    const QString base = mimeType.trimmed().section(QLatin1Char(';'), 0, 0).toLower();
    return base == QLatin1String("image/png");
}

QString Clipboard::preferredMime(const QStringList &mimeTypes)
{
    for (const QString &mime : mimeTypes)
        if (isTextMime(mime)) return mime;
    for (const QString &mime : mimeTypes)
        if (isImageMime(mime)) return mime;
    return {};
}

bool Clipboard::isSensitiveMimeList(const QStringList &mimeTypes)
{
    for (const QString &raw : mimeTypes) {
        const QString mime = raw.trimmed().toLower();
        const int eq = mime.indexOf(QLatin1Char('='));
        const QString name = eq >= 0 ? mime.left(eq).trimmed() : mime;
        const QString value = eq >= 0 ? mime.mid(eq + 1).trimmed() : QString();
        if (name.contains(QLatin1String("passwordmanagerhint"))
            || name.contains(QLatin1String("keepassxc"))
            || name.contains(QLatin1String("keepass"))) {
            return true;
        }
        if ((name.endsWith(QLatin1String(";secret")) || value == QLatin1String("secret"))
            && (name.contains(QLatin1String("hint")) || name.contains(QLatin1String("secret")))) {
            return true;
        }
    }
    return false;
}

QString Clipboard::dataDir()
{
    const QString override = qEnvironmentVariable("TESSERA_CLIPBOARD_DIR");
    if (!override.isEmpty()) return override;
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/tessera");
}

QString Clipboard::pinnedJsonPath() const
{
    return dataDir() + QStringLiteral("/clipboard-pinned.json");
}

QString Clipboard::pinnedImageName(quint64 key) const
{
    return QStringLiteral("clipboard-pinned-%1.png").arg(key);
}

void Clipboard::addText(const QString &raw)
{
    if (!m_enabled || raw.isEmpty()) return;
    QString text = raw;
    while (text.endsWith(QChar(0))) text.chop(1);
    if (text.isEmpty()) return;
    if (text.toUtf8().size() > MaxTextBytes) return;
    if (!m_entries.isEmpty() && !m_entries.first().image && m_entries.first().text == text) return;

    Entry e;
    e.key = m_nextKey++;
    e.text = text;
    e.created = QDateTime::currentMSecsSinceEpoch();
    insertEntry(e);
}

bool Clipboard::addImage(const QByteArray &png)
{
    if (!m_enabled || png.isEmpty() || png.size() > MaxImageBytes) return false;
    if (!m_entries.isEmpty() && m_entries.first().image && m_entries.first().imageData == png)
        return true;

    QImage image;
    if (!image.loadFromData(png, "PNG") || image.isNull()) return false;

    Entry e;
    e.key = m_nextKey++;
    e.image = true;
    e.imageData = png;
    e.created = QDateTime::currentMSecsSinceEpoch();
    {
        QMutexLocker lock(&m_mutex);
        m_images.insert(e.key, image);
    }
    if (!insertEntry(e)) {
        QMutexLocker lock(&m_mutex);
        m_images.remove(e.key);
        return false;
    }
    return true;
}

bool Clipboard::insertEntry(const Entry &entry)
{
    if (m_entries.size() >= MaxEntries) {
        int victim = -1;
        for (int i = m_entries.size() - 1; i >= 0; --i) {
            if (!m_entries.at(i).pinned) {
                victim = i;
                break;
            }
        }
        if (victim < 0) return false; // всё закреплено — новые записи не вытесняют их
        removeEntryAt(victim, true);
    }

    beginInsertRows({}, 0, 0);
    m_entries.prepend(entry);
    endInsertRows();
    emit countChanged();
    emit changed();
    return true;
}

void Clipboard::removeEntryAt(int row, bool deletePinnedFile)
{
    if (row < 0 || row >= m_entries.size()) return;
    const Entry e = m_entries.at(row);

    beginRemoveRows({}, row, row);
    m_entries.removeAt(row);
    endRemoveRows();
    {
        QMutexLocker lock(&m_mutex);
        m_images.remove(e.key);
    }

    if (deletePinnedFile && e.pinned && e.image && !e.savedFile.isEmpty())
        QFile::remove(dataDir() + QLatin1Char('/') + e.savedFile);
    if (e.pinned) savePinned();

    emit countChanged();
    emit changed();
}

void Clipboard::togglePin(int index)
{
    if (index < 0 || index >= m_entries.size()) return;
    Entry &e = m_entries[index];
    e.pinned = !e.pinned;

    if (e.pinned && e.image) {
        QDir().mkpath(dataDir());
        const QString name = pinnedImageName(e.key);
        QFile f(dataDir() + QLatin1Char('/') + name);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(e.imageData);
            f.close();
            e.savedFile = name;
        }
    } else if (!e.pinned && e.image && !e.savedFile.isEmpty()) {
        QFile::remove(dataDir() + QLatin1Char('/') + e.savedFile);
        e.savedFile.clear();
    }

    savePinned();
    const QModelIndex mi = this->index(index, 0);
    emit dataChanged(mi, mi, { PinnedRole });
    emit changed();
}

void Clipboard::removeAt(int index)
{
    removeEntryAt(index, true);
}

void Clipboard::clearAll()
{
    if (!m_entries.isEmpty()) {
        beginResetModel();
        m_entries.clear();
        {
            QMutexLocker lock(&m_mutex);
            m_images.clear();
        }
        endResetModel();
        emit countChanged();
        emit changed();
    }

    // Чистим и закреплённые файлы: «Очистить всё» не оставляет следов.
    const QDir dir(dataDir());
    const QStringList files = dir.entryList({ QStringLiteral("clipboard-pinned-*.png") }, QDir::Files);
    for (const QString &name : files) QFile::remove(dir.filePath(name));
    QFile::remove(pinnedJsonPath());
}

bool Clipboard::copyToSelection(int index)
{
    if (index < 0 || index >= m_entries.size() || !m_backend) return false;
    const Entry &e = m_entries.at(index);
    QByteArray data;
    QStringList mimes;
    if (e.image) {
        data = e.imageData;
        mimes = { QStringLiteral("image/png"), QString::fromLatin1(MarkerMime) };
    } else {
        data = e.text.toUtf8();
        mimes = { QStringLiteral("text/plain;charset=utf-8"),
                  QStringLiteral("text/plain"),
                  QStringLiteral("UTF8_STRING"),
                  QString::fromLatin1(MarkerMime) };
    }
    return m_backend->setSelection(data, mimes);
}

void Clipboard::captureOffer(const QStringList &mimeTypes,
                             const std::function<void(const QString &mime, int fd)> &receive)
{
    if (!m_enabled || mimeTypes.isEmpty()) return;
    if (mimeTypes.contains(QString::fromLatin1(MarkerMime))) return;
    if (isSensitiveMimeList(mimeTypes)) return;

    const QString mime = preferredMime(mimeTypes);
    if (mime.isEmpty()) return;

    int fds[2];
    if (::pipe(fds) != 0) return;
    const int flags = fcntl(fds[0], F_GETFL, 0);
    if (flags >= 0) fcntl(fds[0], F_SETFL, flags | O_NONBLOCK);

    receive(mime, fds[1]);
    ::close(fds[1]);

    const quint64 generation = ++m_captureGeneration;
    readOfferData(fds[0], isImageMime(mime), generation);
}

void Clipboard::readOfferData(int fd, bool image, quint64 generation)
{
    auto *context = new QObject(this);
    auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, context);
    auto *timer = new QTimer(context);
    timer->setSingleShot(true);
    timer->start(5000);

    auto buffer = std::make_shared<QByteArray>();
    auto closed = std::make_shared<bool>(false);
    const int maxBytes = image ? MaxImageBytes : MaxTextBytes;

    auto finish = [this, context, notifier, buffer, closed, fd, image, generation] {
        if (*closed) return;
        *closed = true;
        ::close(fd);
        notifier->setEnabled(false);
        context->deleteLater();
        if (generation != m_captureGeneration) return;
        if (image) addImage(*buffer);
        else addText(QString::fromUtf8(*buffer));
    };

    QObject::connect(notifier, &QSocketNotifier::activated, context, [=] {
        if (*closed) return;
        bool done = false;
        bool tooBig = false;
        for (;;) {
            char chunk[65536];
            const ssize_t n = ::read(fd, chunk, sizeof(chunk));
            if (n > 0) {
                if (buffer->size() + n > maxBytes) {
                    tooBig = true;
                    done = true;
                    break;
                }
                buffer->append(chunk, static_cast<int>(n));
            } else if (n == 0) {
                done = true;
                break;
            } else {
                if (errno == EINTR) continue;
                if (errno == EAGAIN || errno == EWOULDBLOCK) return;
                done = true;
                break;
            }
        }
        if (done) {
            if (tooBig) {
                *closed = true;
                ::close(fd);
                notifier->setEnabled(false);
                context->deleteLater();
                return;
            }
            finish();
        }
    });

    QObject::connect(timer, &QTimer::timeout, context, [=] {
        if (*closed) return;
        *closed = true;
        ::close(fd);
        notifier->setEnabled(false);
        context->deleteLater();
    });
}

void Clipboard::syncEnabled()
{
    const bool on = Store::instance()->value(QStringLiteral("clipboardHistory"), true).toBool();
    if (on == m_enabled) return;
    m_enabled = on;
    if (!on) {
        clearAll();
    } else {
        loadPinned();
    }
    emit enabledChanged();
    emit changed();
}

void Clipboard::setAvailable(bool available)
{
    if (m_available == available) return;
    m_available = available;
    emit availableChanged();
}

void Clipboard::setBackend(std::unique_ptr<ClipboardBackend> backend)
{
    m_backend = std::move(backend);
}

void Clipboard::startBackend()
{
    if (!isWaylandPlatform()) return;
    std::signal(SIGPIPE, SIG_IGN);

    const QStringList globals = dataControlGlobals();
    if (globals.contains(QLatin1String("ext_data_control_manager_v1")))
        setBackend(std::make_unique<ClipboardExtBackend>(this));
    else if (globals.contains(QLatin1String("zwlr_data_control_manager_v1")))
        setBackend(std::make_unique<ClipboardWlrBackend>(this));
}

void Clipboard::loadPinned()
{
    if (!m_entries.isEmpty()) return;

    QFile f(pinnedJsonPath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    if (entries.isEmpty()) return;

    QList<Entry> loaded;
    QHash<quint64, QImage> images;
    const QDir dir(dataDir());
    for (const QJsonValue &value : entries) {
        if (loaded.size() >= MaxEntries) break;
        const QJsonObject object = value.toObject();
        Entry e;
        e.key = m_nextKey++;
        e.pinned = true;
        e.created = static_cast<qint64>(object.value(QStringLiteral("created")).toDouble());
        if (object.value(QStringLiteral("type")).toString() == QLatin1String("image")) {
            const QString name = QFileInfo(object.value(QStringLiteral("file")).toString()).fileName();
            if (name.isEmpty()) continue;
            QFile imageFile(dir.filePath(name));
            if (!imageFile.open(QIODevice::ReadOnly)) continue;
            const QByteArray data = imageFile.read(MaxImageBytes + 1);
            if (data.isEmpty() || data.size() > MaxImageBytes) continue;
            QImage image;
            if (!image.loadFromData(data, "PNG") || image.isNull()) continue;
            e.image = true;
            e.imageData = data;
            e.savedFile = name;
            images.insert(e.key, image);
        } else {
            e.text = object.value(QStringLiteral("text")).toString();
            if (e.text.isEmpty()) continue;
        }
        loaded.append(e);
    }

    if (loaded.isEmpty()) return;
    beginInsertRows({}, 0, loaded.size() - 1);
    m_entries = loaded;
    {
        QMutexLocker lock(&m_mutex);
        m_images = images;
    }
    endInsertRows();
    emit countChanged();
    emit changed();
}

bool Clipboard::savePinned()
{
    QDir().mkpath(dataDir());
    QJsonArray entries;
    for (Entry &e : m_entries) {
        if (!e.pinned) continue;
        QJsonObject object;
        object.insert(QStringLiteral("created"), static_cast<double>(e.created));
        if (e.image) {
            QString name = e.savedFile;
            if (name.isEmpty()) name = pinnedImageName(e.key);
            const QString path = dataDir() + QLatin1Char('/') + name;
            QFileInfo info(path);
            if (!info.exists() || info.size() != e.imageData.size()) {
                QFile file(path);
                if (!file.open(QIODevice::WriteOnly)) return false;
                if (file.write(e.imageData) != e.imageData.size()) return false;
                file.close();
            }
            e.savedFile = name;
            object.insert(QStringLiteral("type"), QStringLiteral("image"));
            object.insert(QStringLiteral("file"), name);
        } else {
            object.insert(QStringLiteral("type"), QStringLiteral("text"));
            object.insert(QStringLiteral("text"), e.text);
        }
        entries.append(object);
    }

    if (entries.isEmpty()) {
        QFile::remove(pinnedJsonPath());
        return true;
    }

    QSaveFile f(pinnedJsonPath());
    if (!f.open(QIODevice::WriteOnly)) return false;
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("entries"), entries);
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

void Clipboard::reloadPinnedForTest()
{
    beginResetModel();
    m_entries.clear();
    {
        QMutexLocker lock(&m_mutex);
        m_images.clear();
    }
    endResetModel();
    emit countChanged();
    emit changed();
    loadPinned();
}

QQuickImageProvider *Clipboard::createImageProvider()
{
    return new ClipboardImageProvider;
}

QImage Clipboard::imageForKey(quint64 key) const
{
    QMutexLocker lock(&m_mutex);
    return m_images.value(key);
}
