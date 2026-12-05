#include "statusnotifier.h"

#include <QGuiApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    // Разбор разных форматов идентификатора SNI (имя сервиса, путь объекта, комбинация)
    const auto t1 = StatusNotifier::parseServiceAndPath(QStringLiteral(":1.42"), QStringLiteral(":1.42"));
    CHECK(t1.service == QStringLiteral(":1.42"));
    CHECK(t1.path == QStringLiteral("/StatusNotifierItem"));

    const auto t2 = StatusNotifier::parseServiceAndPath(QStringLiteral("/org/ayatana/NotificationItem/telegram"), QStringLiteral(":1.99"));
    CHECK(t2.service == QStringLiteral(":1.99"));
    CHECK(t2.path == QStringLiteral("/org/ayatana/NotificationItem/telegram"));

    const auto t3 = StatusNotifier::parseServiceAndPath(QStringLiteral("org.example.App/StatusNotifierItem"));
    CHECK(t3.service == QStringLiteral("org.example.App"));
    CHECK(t3.path == QStringLiteral("/StatusNotifierItem"));

    // Декодирование network-byte-order ARGB32 (A, R, G, B)
    QByteArray argb;
    argb.append(char(0xff)).append(char(0x12)).append(char(0x34)).append(char(0x56)); // pixel 0
    argb.append(char(0x80)).append(char(0xaa)).append(char(0xbb)).append(char(0xcc)); // pixel 1
    const QImage pix = StatusNotifier::decodeArgbPixmap(2, 1, argb);
    CHECK(!pix.isNull());
    CHECK(pix.width() == 2 && pix.height() == 1);
    CHECK(qAlpha(pix.pixel(0, 0)) == 0xff && qRed(pix.pixel(0, 0)) == 0x12 && qGreen(pix.pixel(0, 0)) == 0x34 && qBlue(pix.pixel(0, 0)) == 0x56);
    CHECK(qAlpha(pix.pixel(1, 0)) == 0x80 && qRed(pix.pixel(1, 0)) == 0xaa);

    // Модель SNI: вставка, источник image://sni/, обновление и удаление
    StatusNotifier *sn = StatusNotifier::instance();
    sn->clearForTest();
    CHECK(sn->rowCount() == 0);

    sn->upsertSyntheticForTest(QStringLiteral(":1.42/StatusNotifierItem"), QStringLiteral("telegram"),
                               QStringLiteral("Telegram Desktop"), QStringLiteral("Active"),
                               QStringLiteral("telegram"), pix);
    CHECK(sn->rowCount() == 1);
    const QModelIndex idx = sn->index(0, 0);
    CHECK(sn->data(idx, StatusNotifier::TitleRole).toString() == QStringLiteral("Telegram Desktop"));
    CHECK(sn->data(idx, StatusNotifier::IconSourceRole).toString().startsWith(QStringLiteral("image://sni/")));
    CHECK(!sn->imageForKey(QStringLiteral(":1.42/StatusNotifierItem")).isNull());

    sn->upsertSyntheticForTest(QStringLiteral(":1.42/StatusNotifierItem"), QStringLiteral("telegram"),
                               QStringLiteral("Telegram Desktop"), QStringLiteral("NeedsAttention"),
                               QStringLiteral("telegram"), QImage());
    CHECK(sn->data(idx, StatusNotifier::StatusRole).toString() == QStringLiteral("NeedsAttention"));
    CHECK(sn->data(idx, StatusNotifier::IconSourceRole).toString() == QStringLiteral("telegram"));

    sn->removeSyntheticForTest(QStringLiteral(":1.42/StatusNotifierItem"));
    CHECK(sn->rowCount() == 0);
    return 0;
}
