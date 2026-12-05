#include "autostart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static QVariantMap entryByName(const QVariantList &entries, const QString &fileName)
{
    for (const QVariant &v : entries) {
        if (v.toMap().value(QStringLiteral("fileName")).toString() == fileName)
            return v.toMap();
    }
    return {};
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // Разбор [Desktop Entry] и полей XDG Autostart
    const QString desktop = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Tessera Test\n"
        "Exec=testapp %U --flag %f %% %i\n"
        "Icon=test-icon\n"
        "Terminal=false\n"
        "OnlyShowIn=Tessera;GNOME;\n"
        "NotShowIn=KDE;\n"
        "TryExec=sh\n"
        "X-GNOME-Autostart-enabled=true\n");
    QVariantMap entry = Autostart::parseDesktopEntry(desktop, QStringLiteral("test.desktop"));
    CHECK(entry.value(QStringLiteral("name")).toString() == QStringLiteral("Tessera Test"));
    CHECK(entry.value(QStringLiteral("exec")).toString() == QStringLiteral("testapp %U --flag %f %% %i"));
    CHECK(entry.value(QStringLiteral("icon")).toString() == QStringLiteral("test-icon"));
    CHECK(entry.value(QStringLiteral("onlyShowIn")).toStringList()
          == QStringList({ QStringLiteral("Tessera"), QStringLiteral("GNOME") }));
    CHECK(entry.value(QStringLiteral("notShowIn")).toStringList()
          == QStringList({ QStringLiteral("KDE") }));
    CHECK(entry.value(QStringLiteral("hidden")).toBool() == false);
    CHECK(entry.value(QStringLiteral("gnomeEnabled")).toBool() == true);
    CHECK(entry.value(QStringLiteral("tryExec")).toString() == QStringLiteral("sh"));

    // Коды полей Exec: файловые выкидываются, %% → %, %i → --icon <Icon>
    CHECK(Autostart::execArguments(entry)
          == QStringList({ QStringLiteral("testapp"), QStringLiteral("--flag"),
                           QStringLiteral("%"), QStringLiteral("--icon"),
                           QStringLiteral("test-icon") }));

    // %c и %k подставляются из Name и полного пути .desktop
    QVariantMap named = Autostart::parseDesktopEntry(
        QStringLiteral("[Desktop Entry]\nType=Application\nName=Мой диск\n"
                       "Exec=sh -c \"echo %c %k\"\n"),
        QStringLiteral("named.desktop"));
    named.insert(QStringLiteral("path"), QStringLiteral("/tmp/named.desktop"));
    CHECK(Autostart::execArguments(named)
          == QStringList({ QStringLiteral("sh"), QStringLiteral("-c"),
                           QStringLiteral("echo Мой диск /tmp/named.desktop") }));

    // Имена рабочих столов XDG_CURRENT_DESKTOP разделены двоеточиями
    CHECK(Autostart::desktopNames(QStringLiteral("GNOME:Tessera:"))
          == QStringList({ QStringLiteral("GNOME"), QStringLiteral("Tessera") }));
    CHECK(Autostart::desktopNames(QString()).isEmpty());

    // OnlyShowIn / NotShowIn проверяются без учёта регистра
    CHECK(Autostart::shownIn(entry, { QStringLiteral("GNOME"), QStringLiteral("Tessera") }));
    CHECK(Autostart::shownIn(entry, { QStringLiteral("tessera") }));
    CHECK(!Autostart::shownIn(entry, { QStringLiteral("KDE") }));
    CHECK(!Autostart::shownIn(entry, { QStringLiteral("XFCE") }));

    // Hidden=true, X-GNOME-Autostart-enabled=false, чужой Type и отсутствие Exec
    CHECK(Autostart::isEnabledEntry(entry, { QStringLiteral("Tessera") }));
    QVariantMap hidden = entry;
    hidden.insert(QStringLiteral("hidden"), true);
    CHECK(!Autostart::isEnabledEntry(hidden, { QStringLiteral("Tessera") }));

    QVariantMap gnomeDisabled = entry;
    gnomeDisabled.insert(QStringLiteral("gnomeEnabled"), false);
    CHECK(!Autostart::isEnabledEntry(gnomeDisabled, { QStringLiteral("Tessera") }));

    QVariantMap wrongType = entry;
    wrongType.insert(QStringLiteral("type"), QStringLiteral("Link"));
    CHECK(!Autostart::isEnabledEntry(wrongType, { QStringLiteral("Tessera") }));

    QVariantMap noExec = entry;
    noExec.insert(QStringLiteral("exec"), QString());
    CHECK(!Autostart::isEnabledEntry(noExec, { QStringLiteral("Tessera") }));

    // TryExec: абсолютный путь к исполняемому файлу и несуществующая программа
    CHECK(Autostart::tryExecSatisfied(QString()));
    CHECK(Autostart::tryExecSatisfied(QStringLiteral("/bin/sh")));
    CHECK(!Autostart::tryExecSatisfied(QStringLiteral("/definitely/missing/tessera-test")));
    CHECK(!Autostart::tryExecSatisfied(QStringLiteral("definitely-missing-tessera-test")));

    QVariantMap badTryExec = entry;
    badTryExec.insert(QStringLiteral("tryExec"), QStringLiteral("definitely-missing-tessera-test"));
    CHECK(!Autostart::isEnabledEntry(badTryExec, { QStringLiteral("Tessera") }));

    // Пользовательский файл с тем же именем заменяет системный, включая Hidden=true
    QVariantMap systemA = Autostart::parseDesktopEntry(
        QStringLiteral("[Desktop Entry]\nType=Application\nName=System A\nExec=app-a\n"),
        QStringLiteral("a.desktop"));
    QVariantMap systemB = Autostart::parseDesktopEntry(
        QStringLiteral("[Desktop Entry]\nType=Application\nName=System B\nExec=app-b\n"),
        QStringLiteral("b.desktop"));
    QVariantMap userA = Autostart::parseDesktopEntry(
        QStringLiteral("[Desktop Entry]\nType=Application\nName=User A\nExec=app-a\nHidden=true\n"),
        QStringLiteral("a.desktop"));

    const QVariantList merged = Autostart::mergeEntries({ systemA, systemB }, { userA });
    CHECK(merged.size() == 2);
    const QVariantMap mergedA = entryByName(merged, QStringLiteral("a.desktop"));
    const QVariantMap mergedB = entryByName(merged, QStringLiteral("b.desktop"));
    CHECK(mergedA.value(QStringLiteral("name")).toString() == QStringLiteral("User A"));
    CHECK(mergedA.value(QStringLiteral("hidden")).toBool() == true);
    CHECK(mergedB.value(QStringLiteral("name")).toString() == QStringLiteral("System B"));

    // Пользовательский Hidden=true полностью выключает системную запись
    QVariantList withEnabled;
    for (const QVariant &v : merged) {
        QVariantMap m = v.toMap();
        m.insert(QStringLiteral("enabled"),
                 Autostart::isEnabledEntry(m, { QStringLiteral("Tessera") }));
        withEnabled.append(m);
    }
    CHECK(!entryByName(withEnabled, QStringLiteral("a.desktop")).value(QStringLiteral("enabled")).toBool());
    CHECK(entryByName(withEnabled, QStringLiteral("b.desktop")).value(QStringLiteral("enabled")).toBool());

    // Маркер сеанса: имя файла безопасно и не зависит от лишних символов
    CHECK(Autostart::markerFileName(QStringLiteral("3")) == QStringLiteral("tessera-autostart-3.done"));
    CHECK(!Autostart::markerFileName(QStringLiteral("a/b: c")).contains(QLatin1Char('/')));
    CHECK(Autostart::markerFileName(QString()) == QStringLiteral("tessera-autostart-default.done"));

    // Полный проход: запись из системного каталога запускается один раз, маркер
    // в XDG_RUNTIME_DIR не даёт запустить её снова при перезапуске оболочки.
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const QString runtime = tmp.filePath(QStringLiteral("runtime"));
    const QString config = tmp.filePath(QStringLiteral("config"));
    const QString systemDir = tmp.filePath(QStringLiteral("system"));
    CHECK(QDir().mkpath(runtime));
    CHECK(QDir().mkpath(config + QStringLiteral("/autostart")));
    CHECK(QDir().mkpath(systemDir + QStringLiteral("/autostart")));

    QFile systemEntry(systemDir + QStringLiteral("/autostart/tessera-test.desktop"));
    CHECK(systemEntry.open(QIODevice::WriteOnly));
    systemEntry.write("[Desktop Entry]\nType=Application\nName=Test\nExec=/bin/true\n");
    systemEntry.close();

    qputenv("XDG_CURRENT_DESKTOP", "Tessera");
    qputenv("XDG_RUNTIME_DIR", runtime.toUtf8());
    qputenv("XDG_CONFIG_HOME", config.toUtf8());
    qputenv("XDG_CONFIG_DIRS", systemDir.toUtf8());
    qputenv("XDG_SESSION_ID", "tessera-test-18");
    qunsetenv("WAYLAND_DISPLAY");
    qunsetenv("DISPLAY");

    Autostart autostart;
    CHECK(autostart.list().size() == 1);
    CHECK(autostart.runOnce());
    const QString marker = runtime + QStringLiteral("/tessera/")
        + Autostart::markerFileName(QStringLiteral("tessera-test-18"));
    CHECK(QFileInfo::exists(marker));
    CHECK(!autostart.runOnce());

    // В чужом рабочем столе автозапуск не выполняется и маркер не создаётся.
    qputenv("XDG_CURRENT_DESKTOP", "GNOME");
    qputenv("XDG_SESSION_ID", "tessera-test-18-gnome");
    Autostart foreignSession;
    CHECK(!foreignSession.runOnce());
    CHECK(!QFileInfo::exists(runtime + QStringLiteral("/tessera/")
                             + Autostart::markerFileName(QStringLiteral("tessera-test-18-gnome"))));

    return 0;
}
