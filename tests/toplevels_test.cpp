#include "toplevels.h"

#include <QGuiApplication>
#include <cstdio>
#include <cstring>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static QByteArray makeStates(std::initializer_list<quint32> states)
{
    QByteArray out;
    for (quint32 s : states) {
        out.append(reinterpret_cast<const char *>(&s), sizeof(quint32));
    }
    return out;
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    // Определение сеанса Tessera и собственного окна оболочки
    CHECK(Toplevels::isTesseraSession(QStringLiteral("Tessera")));
    CHECK(Toplevels::isTesseraSession(QStringLiteral("tessera:wlroots")));
    CHECK(!Toplevels::isTesseraSession(QStringLiteral("GNOME")));
    CHECK(!Toplevels::isTesseraSession(QString()));

    CHECK(Toplevels::isOwnWindow(QStringLiteral("io.github.systemdfan.Tessera")));
    CHECK(Toplevels::isOwnWindow(QStringLiteral("tessera-shell")));
    CHECK(!Toplevels::isOwnWindow(QStringLiteral("firefox")));

    // Разбор массива состояний wlr-foreign-toplevel
    const auto st1 = Toplevels::decodeStates(makeStates({ 0, 2 }));
    CHECK(st1.maximized && !st1.minimized && st1.active && !st1.fullscreen);

    const auto st2 = Toplevels::decodeStates(makeStates({ 1, 3 }));
    CHECK(!st2.maximized && st2.minimized && !st2.active && st2.fullscreen);

    const auto stEmpty = Toplevels::decodeStates(QByteArray());
    CHECK(!stEmpty.maximized && !stEmpty.minimized && !stEmpty.active && !stEmpty.fullscreen);

    // Запасной подбор имени иконки по app_id
    CHECK(Toplevels::resolveIconName(QString()) == QStringLiteral("application-x-executable"));
    CHECK(!Toplevels::resolveIconName(QStringLiteral("org.mozilla.firefox")).isEmpty());

    // Модель окон: добавление, обновление, фильтрация собственного окна и удаление
    Toplevels *tl = Toplevels::instance();
    tl->clearForTest();
    CHECK(tl->rowCount() == 0);

    int addedCount = 0;
    QString lastAddedApp;
    QObject::connect(tl, &Toplevels::toplevelAdded, &app, [&](const QString &appId, const QString &) {
        ++addedCount;
        lastAddedApp = appId;
    });

    tl->upsertSyntheticForTest(1, QStringLiteral("Mozilla Firefox"), QStringLiteral("firefox"), st1);
    tl->upsertSyntheticForTest(2, QStringLiteral("Kitty"), QStringLiteral("kitty"), st2);
    tl->upsertSyntheticForTest(3, QStringLiteral("Tessera"), QStringLiteral("io.github.systemdfan.Tessera"), st1);
    CHECK(tl->rowCount() == 2);
    CHECK(addedCount == 2);
    CHECK(lastAddedApp == QStringLiteral("kitty"));

    const QModelIndex idx0 = tl->index(0, 0);
    CHECK(tl->data(idx0, Toplevels::TitleRole).toString() == QStringLiteral("Mozilla Firefox"));
    CHECK(tl->data(idx0, Toplevels::AppIdRole).toString() == QStringLiteral("firefox"));
    CHECK(tl->data(idx0, Toplevels::ActiveRole).toBool() == true);
    CHECK(tl->data(idx0, Toplevels::MaximizedRole).toBool() == true);

    tl->upsertSyntheticForTest(1, QStringLiteral("Tessera — Docs"), QStringLiteral("firefox"), st2);
    CHECK(tl->rowCount() == 2);
    CHECK(addedCount == 2); // обновление существующего окна не должно слать toplevelAdded
    CHECK(tl->data(tl->index(0, 0), Toplevels::TitleRole).toString() == QStringLiteral("Tessera — Docs"));
    CHECK(tl->data(tl->index(0, 0), Toplevels::MinimizedRole).toBool() == true);

    tl->removeSyntheticForTest(1);
    CHECK(tl->rowCount() == 1);
    tl->clearForTest();
    CHECK(tl->rowCount() == 0);
    return 0;
}
