#include "notifications.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QTime>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // Проверка определения сеанса Tessera
    CHECK(Notifications::isTesseraSession(QStringLiteral("Tessera")));
    CHECK(Notifications::isTesseraSession(QStringLiteral("tessera:wlroots")));
    CHECK(!Notifications::isTesseraSession(QStringLiteral("GNOME")));
    CHECK(!Notifications::isTesseraSession(QStringLiteral("KDE")));
    CHECK(!Notifications::isTesseraSession(QString()));

    // Нормализация desktop-entry и сопоставление с приложением
    CHECK(Notifications::normalizeDesktopEntry(QStringLiteral("org.telegram.desktop.desktop")) == QStringLiteral("org.telegram.desktop"));
    CHECK(Notifications::normalizeDesktopEntry(QStringLiteral("/usr/share/applications/Firefox.desktop")) == QStringLiteral("firefox"));
    CHECK(Notifications::normalizeDesktopEntry(QStringLiteral("  ")) == QString());

    QVariantMap hints;
    hints.insert(QStringLiteral("desktop-entry"), QStringLiteral("org.telegram.desktop.desktop"));
    CHECK(Notifications::resolveDesktopEntry(QStringLiteral("Telegram Desktop"), hints) == QStringLiteral("org.telegram.desktop"));
    CHECK(Notifications::resolveDesktopEntry(QStringLiteral("Firefox"), {}) == QStringLiteral("firefox"));

    // Разбор actions и очистка HTML/Pango-разметки
    const QVariantList acts = Notifications::parseActions({
        QStringLiteral("default"), QStringLiteral("Открыть"),
        QStringLiteral("reply"), QStringLiteral("Ответить"),
        QStringLiteral("dangling")
    });
    CHECK(acts.size() == 2);
    CHECK(acts.at(0).toMap().value(QStringLiteral("key")) == QStringLiteral("default"));
    CHECK(acts.at(1).toMap().value(QStringLiteral("label")) == QStringLiteral("Ответить"));

    CHECK(Notifications::stripMarkup(QStringLiteral("<b>Привет</b> &amp; &lt;мир&gt;")) == QStringLiteral("Привет & <мир>"));
    CHECK(Notifications::resolveTimeoutMs(-1) == 6000);
    CHECK(Notifications::resolveTimeoutMs(0) == 0);
    CHECK(Notifications::resolveTimeoutMs(250) == 1000);
    CHECK(Notifications::resolveTimeoutMs(4500) == 4500);

    // Хранилище (максимум 50), replaces_id, счётчики по appId/appName, закрытие и действия
    Notifications *n = Notifications::instance();
    n->clearAll();
    CHECK(n->unreadCount() == 0);
    CHECK(n->items().isEmpty());

    QVariantMap tgHints;
    tgHints.insert(QStringLiteral("desktop-entry"), QStringLiteral("org.telegram.desktop"));
    const uint id1 = n->receiveNotification(
        QStringLiteral("Telegram Desktop"), 0, QStringLiteral("telegram"),
        QStringLiteral("<b>Алиса</b>"), QStringLiteral("Привет!"),
        { QStringLiteral("default"), QStringLiteral("Открыть") }, tgHints, -1);
    CHECK(id1 > 0);
    CHECK(n->unreadCount() == 1);
    CHECK(n->unreadForApp(QStringLiteral("org.telegram.desktop"), QStringLiteral("Telegram Desktop")) == 1);
    CHECK(n->unreadForApp(QStringLiteral("firefox"), QStringLiteral("Firefox")) == 0);
    CHECK(n->currentToast().value(QStringLiteral("id")).toUInt() == id1);
    CHECK(n->currentToast().value(QStringLiteral("summary")) == QStringLiteral("Алиса"));

    // Обновление существующего уведомления через replaces_id
    const uint id1r = n->receiveNotification(
        QStringLiteral("Telegram Desktop"), id1, QStringLiteral("telegram"),
        QStringLiteral("Алиса"), QStringLiteral("Два новых сообщения"),
        { QStringLiteral("default"), QStringLiteral("Открыть") }, tgHints, 5000);
    CHECK(id1r == id1);
    CHECK(n->unreadCount() == 1);
    CHECK(n->items().size() == 1);
    CHECK(n->items().first().toMap().value(QStringLiteral("body")) == QStringLiteral("Два новых сообщения"));

    // Клик по тосту вызывает ActionInvoked и помечает прочитанным
    uint invokedId = 0;
    QString invokedKey;
    QObject::connect(n, &Notifications::actionInvoked, &app, [&](uint id, const QString &key) {
        invokedId = id;
        invokedKey = key;
    });
    n->invokeAction(id1, QStringLiteral("default"));
    CHECK(invokedId == id1);
    CHECK(invokedKey == QStringLiteral("default"));
    CHECK(n->unreadCount() == 0);
    CHECK(n->currentToast().isEmpty());

    // Проверка лимита в 50 уведомлений
    for (int i = 0; i < 60; ++i) {
        n->receiveNotification(QStringLiteral("Firefox"), 0, QStringLiteral("firefox"),
                               QStringLiteral("Заголовок %1").arg(i), QStringLiteral("Текст"),
                               {}, {}, -1);
    }
    CHECK(n->items().size() == Notifications::MaxHistory);
    CHECK(n->unreadCount() == Notifications::MaxHistory);
    CHECK(n->unreadForApp(QStringLiteral("firefox"), QStringLiteral("Firefox")) == Notifications::MaxHistory);

    n->markAppRead(QStringLiteral("firefox"), QStringLiteral("Firefox"));
    CHECK(n->unreadCount() == 0);
    CHECK(n->items().size() == Notifications::MaxHistory);

    // Модель действий: уведомление диска отдаёт кнопки open/ignore, а вызов
    // действия из QML помечает уведомление прочитанным и закрывает тост.
    const uint driveId = n->receiveNotification(
        QStringLiteral("Tessera"), 0, QStringLiteral("drive-removable-media"),
        QStringLiteral("Подключён диск USB"), QStringLiteral("Открыть или игнорировать"),
        { QStringLiteral("open"), QStringLiteral("Открыть"),
          QStringLiteral("ignore"), QStringLiteral("Игнорировать") }, {}, 0);
    CHECK(driveId > 0);
    CHECK(n->unreadCount() == 1);
    CHECK(n->currentToast().value(QStringLiteral("id")).toUInt() == driveId);
    const QVariantList driveActions = n->currentToast().value(QStringLiteral("actions")).toList();
    CHECK(driveActions.size() == 2);
    CHECK(driveActions.at(0).toMap().value(QStringLiteral("key")) == QStringLiteral("open"));
    CHECK(driveActions.at(0).toMap().value(QStringLiteral("label")) == QStringLiteral("Открыть"));
    CHECK(driveActions.at(1).toMap().value(QStringLiteral("key")) == QStringLiteral("ignore"));
    CHECK(driveActions.at(1).toMap().value(QStringLiteral("label")) == QStringLiteral("Игнорировать"));

    invokedId = 0;
    invokedKey.clear();
    n->invokeAction(driveId, QStringLiteral("open"));
    CHECK(invokedId == driveId);
    CHECK(invokedKey == QStringLiteral("open"));
    CHECK(n->unreadCount() == 0);
    CHECK(n->currentToast().isEmpty());
    n->dismiss(driveId);

    // Истечение и удаление
    const uint id2 = n->receiveNotification(QStringLiteral("System"), 0, QString(),
                                            QStringLiteral("Диск"), QStringLiteral("Смонтирован"), {}, {}, -1);
    CHECK(n->currentToast().value(QStringLiteral("id")).toUInt() == id2);
    n->expireToast(id2);
    CHECK(n->currentToast().isEmpty());
    CHECK(n->unreadCount() == 1);

    n->dismiss(id2);
    CHECK(n->unreadCount() == 0);
    CHECK(n->items().size() == Notifications::MaxHistory - 1);

    // Режим «Не беспокоить»: уведомления попадают в историю, но тосты не всплывают
    n->setDnd(true);
    CHECK(n->dnd() == true);
    const uint dndId = n->receiveNotification(QStringLiteral("Mail"), 0, QString(),
                                              QStringLiteral("Письмо"), QStringLiteral("Скрытый тост"), {}, {}, -1);
    CHECK(dndId > 0);
    CHECK(n->unreadCount() == 1);
    CHECK(n->currentToast().isEmpty());

    n->setDnd(false);
    CHECK(n->dnd() == false);
    const uint afterDndId = n->receiveNotification(QStringLiteral("Mail"), 0, QString(),
                                                   QStringLiteral("Письмо 2"), QStringLiteral("Показан тост"), {}, {}, -1);
    CHECK(n->currentToast().value(QStringLiteral("id")).toUInt() == afterDndId);

    // Относительное время для центра уведомлений (task#36)
    const QDateTime now = QDateTime(QDate(2026, 12, 6), QTime(15, 0));
    const qint64 nowMs = now.toMSecsSinceEpoch();
    const auto at = [&now](int days, int hour, int minute) {
        return QDateTime(now.date().addDays(days), QTime(hour, minute)).toMSecsSinceEpoch();
    };
    CHECK(Notifications::relativeTimeText(nowMs - 30'000, nowMs) == QStringLiteral("только что"));
    CHECK(Notifications::relativeTimeText(nowMs - 5 * 60'000, nowMs) == QStringLiteral("5 мин назад"));
    CHECK(Notifications::relativeTimeText(at(0, 14, 0), nowMs) == QStringLiteral("1 ч назад"));
    CHECK(Notifications::relativeTimeText(at(-1, 14, 20), nowMs) == QStringLiteral("вчера, 14:20"));
    CHECK(Notifications::relativeTimeText(at(-2, 9, 5), nowMs) == QStringLiteral("04.12, 09:05"));
    CHECK(Notifications::relativeTimeText(QDateTime(QDate(2025, 12, 31), QTime(23, 0)).toMSecsSinceEpoch(), nowMs)
          == QStringLiteral("31.12.2025, 23:00"));
    CHECK(Notifications::relativeTimeText(0, nowMs).isEmpty());

    n->clearAll();
    CHECK(n->items().isEmpty());
    return 0;
}
