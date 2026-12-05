#include "clipboard.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

namespace {

QString textAt(const Clipboard *clipboard, int row)
{
    return clipboard->index(row, 0).data(Clipboard::TextRole).toString();
}

QString kindAt(const Clipboard *clipboard, int row)
{
    return clipboard->index(row, 0).data(Clipboard::KindRole).toString();
}

bool pinnedAt(const Clipboard *clipboard, int row)
{
    return clipboard->index(row, 0).data(Clipboard::PinnedRole).toBool();
}

quint64 keyAt(const Clipboard *clipboard, int row)
{
    return clipboard->index(row, 0).data(Clipboard::KeyRole).toULongLong();
}

QByteArray makePng(const QSize &size, const QColor &color)
{
    QImage image(size, QImage::Format_RGB32);
    image.fill(color);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

bool hasPinnedFile(const Clipboard *clipboard)
{
    return QFile::exists(Clipboard::dataDir() + QStringLiteral("/clipboard-pinned.json"));
}

int pinnedFileCount(const Clipboard *clipboard)
{
    QFile file(Clipboard::dataDir() + QStringLiteral("/clipboard-pinned.json"));
    if (!file.open(QIODevice::ReadOnly)) return -1;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    return root.value(QStringLiteral("entries")).toArray().size();
}

} // namespace

int main(int argc, char **argv)
{
    QTemporaryDir temp;
    if (!temp.isValid()) {
        std::fprintf(stderr, "FAIL: cannot create temporary directory\n");
        return 1;
    }
    const QByteArray root = temp.path().toUtf8();
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("XDG_CONFIG_HOME", root + "/config");
    qputenv("XDG_DATA_HOME", root + "/data");
    qputenv("TESSERA_CONFIG", root + "/config/tessera-shell/layout.json");
    qputenv("TESSERA_CLIPBOARD_DIR", root + "/clipboard");

    QGuiApplication app(argc, argv);
    Clipboard *clipboard = Clipboard::instance();

    // --- фильтры MIME -------------------------------------------------------
    CHECK(Clipboard::isTextMime("text/plain;charset=utf-8"));
    CHECK(Clipboard::isTextMime("text/plain"));
    CHECK(Clipboard::isTextMime("UTF8_STRING"));
    CHECK(!Clipboard::isTextMime("text/html"));
    CHECK(Clipboard::isImageMime("image/png"));
    CHECK(!Clipboard::isImageMime("image/jpeg"));

    CHECK(Clipboard::preferredMime({ "text/html", "text/plain", "image/png" }) == "text/plain");
    CHECK(Clipboard::preferredMime({ "text/html", "image/png" }) == "image/png");
    CHECK(Clipboard::preferredMime({ "text/html" }).isEmpty());

    CHECK(Clipboard::isSensitiveMimeList({ "text/plain", "x-kde-passwordManagerHint" }));
    CHECK(Clipboard::isSensitiveMimeList({ "text/plain", "x-kde-passwordManagerHint=secret" }));
    CHECK(Clipboard::isSensitiveMimeList({ "application/x-kde-passwordManagerHint=secret" }));
    CHECK(Clipboard::isSensitiveMimeList({ "text/plain", "application/x-keepassxc-secret" }));
    CHECK(Clipboard::isSensitiveMimeList({ "X-KDE-PASSWORDMANAGERHINT" }));
    CHECK(!Clipboard::isSensitiveMimeList({ "text/plain;charset=utf-8", "image/png" }));

    // --- дедупликация соседних записей -------------------------------------
    clipboard->clearAll();
    CHECK(clipboard->rowCount() == 0);
    clipboard->addText("one");
    clipboard->addText("one");
    CHECK(clipboard->rowCount() == 1);
    clipboard->addText("two");
    CHECK(clipboard->rowCount() == 2);
    CHECK(textAt(clipboard, 0) == "two");
    clipboard->addText("one");
    CHECK(clipboard->rowCount() == 3);   // «one» уже не соседняя запись
    CHECK(textAt(clipboard, 0) == "one");
    CHECK(kindAt(clipboard, 0) == "text");

    // --- лимит истории ------------------------------------------------------
    clipboard->clearAll();
    for (int i = 0; i < Clipboard::MaxEntries + 5; ++i)
        clipboard->addText(QStringLiteral("entry %1").arg(i));
    CHECK(clipboard->rowCount() == Clipboard::MaxEntries);
    CHECK(textAt(clipboard, 0) == QStringLiteral("entry %1").arg(Clipboard::MaxEntries + 4));
    CHECK(textAt(clipboard, Clipboard::MaxEntries - 1) == QStringLiteral("entry 5"));

    // --- закрепление, сохранение и снятие ----------------------------------
    clipboard->clearAll();
    clipboard->addText("pinned text");
    CHECK(!hasPinnedFile(clipboard));
    clipboard->togglePin(0);
    CHECK(pinnedAt(clipboard, 0));
    CHECK(hasPinnedFile(clipboard));
    CHECK(pinnedFileCount(clipboard) == 1);

    clipboard->reloadPinnedForTest();
    CHECK(clipboard->rowCount() == 1);
    CHECK(textAt(clipboard, 0) == "pinned text");
    CHECK(pinnedAt(clipboard, 0));

    clipboard->togglePin(0);
    CHECK(!pinnedAt(clipboard, 0));
    CHECK(!hasPinnedFile(clipboard));

    // --- картинки -----------------------------------------------------------
    clipboard->clearAll();
    const QByteArray png = makePng(QSize(20, 10), Qt::red);
    CHECK(!png.isEmpty());
    CHECK(clipboard->addImage(png));
    CHECK(clipboard->rowCount() == 1);
    CHECK(kindAt(clipboard, 0) == "image");
    CHECK(clipboard->imageForKey(keyAt(clipboard, 0)).size() == QSize(20, 10));
    CHECK(clipboard->addImage(png));       // повтор подряд не дублируется
    CHECK(clipboard->rowCount() == 1);
    CHECK(!clipboard->addImage(QByteArray("not a png")));
    CHECK(!clipboard->addImage(QByteArray(Clipboard::MaxImageBytes + 1, '\0')));

    clipboard->togglePin(0);
    CHECK(pinnedAt(clipboard, 0));
    const QString pinnedImage = Clipboard::dataDir()
        + QStringLiteral("/clipboard-pinned-%1.png").arg(keyAt(clipboard, 0));
    CHECK(QFile::exists(pinnedImage));

    // --- «Очистить всё» -----------------------------------------------------
    clipboard->addText("another");
    CHECK(clipboard->rowCount() == 2);
    clipboard->clearAll();
    CHECK(clipboard->rowCount() == 0);
    CHECK(!hasPinnedFile(clipboard));
    CHECK(!QFile::exists(pinnedImage));

    std::printf("clipboard tests passed: dedupe, limits, pin/unpin, password hints, images, clear\n");
    return 0;
}
