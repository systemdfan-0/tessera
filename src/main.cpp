// Tessera — начальный экран с плитками для Linux.
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QPainter>
#include <QWindow>
#include <QTimer>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>

#include "appmodel.h"
#include "iconprovider.h"
#include "pixelart.h"
#include "updates.h"
#include "quicksettings.h"
#include "audiolevel.h"
#include "notifications.h"
#include "toplevels.h"
#include "inputsettings.h"
#include "displays.h"
#include "audiomixer.h"
#include "networkcontrol.h"
#include "bluetoothcontrol.h"
#include "statusnotifier.h"
#include "themesync.h"
#include "autostart.h"
#include "drives.h"
#include "screensaver.h"
#include "clipboard.h"
#include <QFileInfo>
#include "media.h"
#include "sysinfo.h"
#include "launcher.h"
#include "livedata.h"
#include "shell.h"
#include "store.h"
#include "defaultapps.h"

// Служебный режим для tessera-session: обновляет пользовательский wayfire.ini
// до версии системного шаблона, перенося только пользовательские ключи.
// Работает без графической платформы и не требует запущенного композитора.
static int runWayfireConfigMigration(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--migrate-wayfire-config") != 0) continue;
        if (i + 2 >= argc) {
            fprintf(stderr, "tessera-shell --migrate-wayfire-config: нужно указать <user-ini> <system-ini>\n");
            return 2;
        }
        const QString userIni = QString::fromLocal8Bit(argv[i + 1]);
        const QString systemIni = QString::fromLocal8Bit(argv[i + 2]);

        QCoreApplication app(argc, argv);
        const InputSettings::WayfireMigrationResult result =
            InputSettings::migrateUserWayfireIni(userIni, systemIni);
        if (!result.ok()) {
            fprintf(stderr, "tessera-shell: миграция wayfire.ini не удалась: %s\n",
                    qPrintable(result.error));
            return 1;
        }

        const char *action = result.action == InputSettings::WayfireMigrationAction::Seeded ? "seeded"
            : result.action == InputSettings::WayfireMigrationAction::Migrated ? "migrated"
            : result.action == InputSettings::WayfireMigrationAction::Repaired ? "repaired"
            : "unchanged";
        // Диагностика в stderr: tessera-session подставляет stdout функции
        // resolve_wayfire_config в путь к конфигу и не должен его засорять.
        fprintf(stderr, "tessera-shell: wayfire.ini %s (%d -> %d)%s%s\n",
                action, result.oldVersion, result.newVersion,
                result.backupPath.isEmpty() ? "" : ", backup: ",
                result.backupPath.isEmpty() ? "" : qPrintable(result.backupPath));
        return 0;
    }
    return -1;
}

int main(int argc, char *argv[])
{
    if (const int migrationResult = runWayfireConfigMigration(argc, argv); migrationResult >= 0)
        return migrationResult;

    // Режим скриншота работает без экрана (для проверок и CI)
    bool shot = false;
    QByteArray shotSize = "1920x1080";
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--screenshot") == 0) shot = true;
        if (qstrcmp(argv[i], "--size") == 0 && i + 1 < argc) shotSize = argv[i + 1];
    }
    if (shot && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        // виртуальный экран нужного размера для offscreen-платформы
        const QList<QByteArray> wh = shotSize.split('x');
        QTemporaryFile *cfg = new QTemporaryFile(QDir::tempPath() + "/tessera-screen-XXXXXX.json");
        cfg->setAutoRemove(true);
        if (cfg->open()) {
            cfg->write("{\"screens\":[{\"name\":\"shot\",\"x\":0,\"y\":0,\"width\":" + wh.value(0, "1920") + ",\"height\":" + wh.value(1, "1080") + ",\"logicalDpi\":96,\"dpr\":1}]}");
            cfg->flush();
            qputenv("QT_QPA_PLATFORM", "offscreen:configfile=" + cfg->fileName().toLocal8Bit());
        } else qputenv("QT_QPA_PLATFORM", "offscreen");
    }

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName("tessera-shell");
    QGuiApplication::setApplicationDisplayName("Tessera");
    QGuiApplication::setApplicationVersion(TESSERA_VERSION);
    QGuiApplication::setDesktopFileName("io.github.systemdfan.Tessera");
    QGuiApplication::setQuitOnLastWindowClosed(false);

    QCommandLineParser cli;
    cli.setApplicationDescription("Tessera — начальный экран с живыми плитками.\n"
                                  "Повторный запуск показывает или прячет Пуск: привяжите `tessera-shell` к клавише Super.");
    cli.addHelpOption();
    cli.addVersionOption();
    cli.addPositionalArgument("command", "toggle (по умолчанию), show, hide, quit, settings, pcsettings[:категория], charms, glance, switcher, search, layout-next, clipboard, notifications, volume-up, volume-down, mute, mic-mute, brightness-up, brightness-down или wallpaper <картинка>", "[command] [file]");
    QCommandLineOption windowed("windowed", "Открыть в окне, а не на весь экран");
    QCommandLineOption taskbarOpt("taskbar", "Включить панель задач даже вне сеанса Tessera");
    QCommandLineOption screenshot("screenshot", "Сохранить снимок интерфейса в файл и выйти", "file");
    QCommandLineOption size("size", "Размер окна для --screenshot, например 1920x1080", "WxH", "1920x1080");
    QCommandLineOption delay("delay", "Пауза перед снимком, мс", "ms", "1800");
    QCommandLineOption view("view", "Экран при запуске: start, apps, settings, pcsettings[:категория], edit, glance, switcher, clipboard, notifications, quick, popover:<audio|wifi|bluetooth|calendar>, osd:<volume|mute|brightness>", "name", "start");
    QCommandLineOption dry("dry-run", "Не запускать приложения, только писать в журнал");
    QCommandLineOption actions("actions", "Для --screenshot: действия до снимка, например \"click:300,400;wait:400;rclick:300,400;drag:300,400,900,400;wheel:800,400,0,-300;type:fir;key:esc\"", "list");
    cli.addOptions({ windowed, taskbarOpt, screenshot, size, delay, view, dry, actions });
    cli.process(app);

    Shell *shell = Shell::instance();
    shell->setWindowed(cli.isSet(windowed) || shot);
    shell->setTaskbarFlag(cli.isSet(taskbarOpt));
    shell->setStartView(cli.value(view));
    Launcher::instance()->setDryRun(cli.isSet(dry) || shot);

    QString wallpaperPath;
    if (!shot) {
        QString cmd = cli.positionalArguments().value(0, "toggle");
        if (cmd == "wallpaper") {
            const QFileInfo fi(cli.positionalArguments().value(1));
            if (!fi.isFile()) { fprintf(stderr, "tessera-shell wallpaper: файл не найден: %s\n", qPrintable(fi.filePath())); return 2; }
            wallpaperPath = fi.absoluteFilePath();
            cmd = "wallpaper " + wallpaperPath;
        }
        if (!shell->listenOrForward(cmd)) return 0; // оболочка уже запущена — команда передана ей
        if (cmd == "quit") return 0;
        // «hide» без запущенной оболочки: поднимаем рабочий стол и панель задач,
        // но экран «Пуск» не показываем.
        if (cmd == "hide") shell->setStartView("hidden");
        // Клавиши мультимедиа не должны открывать Пуск: OSD — отдельное окно.
        const bool mediaCommand = cmd == "volume-up" || cmd == "volume-down" || cmd == "mute"
            || cmd == "mic-mute" || cmd == "brightness-up" || cmd == "brightness-down";
        if (mediaCommand && !cli.isSet(view)) shell->setStartView("hidden");
        // Центр уведомлений — отдельное окно у правого края: первый запуск не
        // должен заодно показывать экран «Пуск».
        if (cmd == "notifications" && !cli.isSet(view)) shell->setStartView("hidden");
        if (cmd == "settings") shell->setStartView("settings");
        if (cmd.startsWith("pcsettings")) shell->setStartView(cmd);
        if (cmd == "glance") QTimer::singleShot(0, shell, [shell] { emit shell->glanceRequested(); });
        if (cmd == "switcher") QTimer::singleShot(0, shell, [shell] { emit shell->switcherRequested(); });
        if (cmd == "search") QTimer::singleShot(0, shell, [shell] { emit shell->searchRequested(); });
        if (cmd == "clipboard") QTimer::singleShot(0, shell, [shell] { emit shell->clipboardRequested(); });
        if (cmd == "notifications") QTimer::singleShot(0, shell, [shell] { emit shell->notificationsRequested(); });
        if (mediaCommand) QTimer::singleShot(0, shell, [shell, cmd] {
            if (cmd == "volume-up") emit shell->volumeUpRequested();
            else if (cmd == "volume-down") emit shell->volumeDownRequested();
            else if (cmd == "mute") emit shell->muteRequested();
            else if (cmd == "mic-mute") emit shell->micMuteRequested();
            else if (cmd == "brightness-up") emit shell->brightnessUpRequested();
            else if (cmd == "brightness-down") emit shell->brightnessDownRequested();
        });
    }

    for (const char *f : { ":/qt/qml/Tessera/fonts/FiraSans-Light.ttf", ":/qt/qml/Tessera/fonts/FiraSans-Regular.ttf",
                           ":/qt/qml/Tessera/fonts/FiraSans-Medium.ttf", ":/qt/qml/Tessera/fonts/FiraSans-SemiBold.ttf" })
        QFontDatabase::addApplicationFont(QString::fromLatin1(f));
    Icons::setupTheme();

    // Общие объекты ядра: QML видит те же экземпляры, что и C++
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Apps", AppModel::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Icons", Icons::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Launcher", Launcher::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Store", Store::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Sys", SysInfo::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Updates", Updates::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "QuickSettings", QuickSettings::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "AudioLevel", AudioLevel::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Notifications", Notifications::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Toplevels", Toplevels::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "InputSettings", InputSettings::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Displays", Displays::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "AudioMixer", AudioMixer::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "NetworkControl", NetworkControl::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "BluetoothControl", BluetoothControl::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Tray", StatusNotifier::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "ThemeSync", ThemeSync::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Clipboard", Clipboard::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Media", Media::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Autostart", Autostart::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Drives", Drives::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Shell", shell);
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "Live", LiveData::instance());
    qmlRegisterSingletonInstance("Tessera.Core", 1, 0, "DefaultApps", DefaultApps::instance());

    QObject::connect(shell, &Shell::layoutNextRequested,
                     InputSettings::instance(), &InputSettings::nextLayout);

    if (!shot || qEnvironmentVariableIsSet("TESSERA_NOTIFICATIONS_ENABLE"))
        Notifications::instance()->startService();
    if (shot && qEnvironmentVariableIsSet("TESSERA_FAKE_NOTIFICATIONS"))
        Notifications::instance()->seedDemoNotifications();
    if (!shot || qEnvironmentVariableIsSet("TESSERA_SNI_ENABLE"))
        StatusNotifier::instance()->startService();

    const bool inTesseraSession =
        Notifications::isTesseraSession(qEnvironmentVariable("XDG_CURRENT_DESKTOP"));
    if (!shot && inTesseraSession && !qEnvironmentVariableIsSet("TESSERA_DISABLE_IDLE_INHIBIT"))
        ScreenSaver::instance()->startService();

    QQmlApplicationEngine engine;
    engine.addImageProvider("icon", new IconProvider);
    engine.addImageProvider("pixelart", new PixelArtProvider);
    engine.addImageProvider("sni", new StatusNotifierImageProvider(StatusNotifier::instance()));
    engine.addImageProvider("clipboard", Clipboard::instance()->createImageProvider());
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Tessera", "Main");
    if (engine.rootObjects().isEmpty()) return 1;
    if (!wallpaperPath.isEmpty()) QTimer::singleShot(0, shell, [shell, wallpaperPath] { emit shell->wallpaperRequested(wallpaperPath); });

    // Сеансовые службы: XDG autostart и съёмные диски. В режиме скриншота и в
    // чужих DE ничего не запускаем и не читаем пользовательские приложения.
    if (!shot && inTesseraSession) {
        if (!qEnvironmentVariableIsSet("TESSERA_DISABLE_AUTOSTART"))
            Autostart::instance()->runOnce();
        if (!qEnvironmentVariableIsSet("TESSERA_DISABLE_DRIVES"))
            Drives::instance()->start();
    }

    if (shot) {
        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        const QStringList wh = cli.value(size).split('x');
        win->resize(wh.value(0).toInt(), wh.value(1).toInt());
        const QString out = cli.value(screenshot);
        // Сценарий ввода для проверок без экрана
        int t = 900;
        for (const QString &step : cli.value(actions).split(';', Qt::SkipEmptyParts)) {
            const QString kind = step.section(':', 0, 0), arg = step.section(':', 1);
            const QStringList n = arg.split(',');
            if (kind == "wait") { t += arg.toInt(); continue; }
            QTimer::singleShot(t, &app, [win, kind, arg, n] {
                auto mouse = [win](QEvent::Type type, QPointF p, Qt::MouseButton b, Qt::MouseButtons bs) {
                    QMouseEvent e(type, p, win->mapToGlobal(p), b, bs, Qt::NoModifier);
                    QCoreApplication::sendEvent(win, &e);
                };
                if (kind == "click" || kind == "rclick") {
                    const QPointF p(n.value(0).toDouble(), n.value(1).toDouble());
                    const Qt::MouseButton b = kind == "click" ? Qt::LeftButton : Qt::RightButton;
                    mouse(QEvent::MouseMove, p, Qt::NoButton, Qt::NoButton);
                    mouse(QEvent::MouseButtonPress, p, b, b);
                    mouse(QEvent::MouseButtonRelease, p, b, Qt::NoButton);
                } else if (kind == "move") {
                    mouse(QEvent::MouseMove, QPointF(n.value(0).toDouble(), n.value(1).toDouble()), Qt::NoButton, Qt::NoButton);
                } else if (kind == "wheel") {
                    const QPointF p(n.value(0).toDouble(), n.value(1).toDouble());
                    QWheelEvent e(p, win->mapToGlobal(p), QPoint(), QPoint(n.value(2).toInt(), n.value(3).toInt()),
                                  Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                    QCoreApplication::sendEvent(win, &e);
                } else if (kind == "press") {
                    const QPointF p(n.value(0).toDouble(), n.value(1).toDouble());
                    mouse(QEvent::MouseMove, p, Qt::NoButton, Qt::NoButton);
                    mouse(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton);
                } else if (kind == "drag") {
                    const QPointF a(n.value(0).toDouble(), n.value(1).toDouble()), b(n.value(2).toDouble(), n.value(3).toDouble());
                    mouse(QEvent::MouseMove, a, Qt::NoButton, Qt::NoButton);
                    mouse(QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton);
                    for (int i = 1; i <= 12; ++i) mouse(QEvent::MouseMove, a + (b - a) * i / 12.0, Qt::NoButton, Qt::LeftButton);
                    mouse(QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton);
                } else if (kind == "type") {
                    for (const QChar c : arg) {
                        QKeyEvent d(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
                        QCoreApplication::sendEvent(win, &d);
                        QKeyEvent u(QEvent::KeyRelease, 0, Qt::NoModifier, QString(c));
                        QCoreApplication::sendEvent(win, &u);
                    }
                } else if (kind == "key") {
                    int k = arg == "esc" ? Qt::Key_Escape : arg == "enter" ? Qt::Key_Return
                          : arg == "up" ? Qt::Key_Up : arg == "down" ? Qt::Key_Down : arg == "left" ? Qt::Key_Left : arg == "right" ? Qt::Key_Right : 0;
                    QString text;
                    if (!k && arg.size() == 1 && arg[0].isLetter()) { k = Qt::Key_A + (arg[0].toLower().unicode() - 'a'); text = arg; }
                    QKeyEvent d(QEvent::KeyPress, k, Qt::NoModifier, text);
                    QCoreApplication::sendEvent(win, &d);
                }
            });
            t += 120;
        }
        QTimer::singleShot(qMax(t + 600, cli.value(delay).toInt()), &app, [win, out] {
            QImage img = win->grabWindow();
            // Отладочные панели (буфер обмена, popover:<режим>) живут в отдельных
            // окнах. Для проверки накладываем их на снимок главного окна.
            QPainter painter(&img);
            for (QWindow *w : QGuiApplication::topLevelWindows()) {
                if (!w->isVisible() || w->objectName() != QStringLiteral("tesseraDebugOverlay")) continue;
                auto *qw = qobject_cast<QQuickWindow *>(w);
                if (!qw) continue;
                const QImage overlay = qw->grabWindow();
                if (overlay.isNull()) continue;
                // OSD прижат к нижнему центру; панели — справа снизу.
                int ox = img.width() - overlay.width() - 16;
                int oy = img.height() - overlay.height() - 64;
                const QString anchor = w->property("tesseraOverlayAnchor").toString();
                const int margin = qMax(0, w->property("tesseraOverlayMargin").toInt());
                if (anchor == QLatin1String("topLeft")) {
                    ox = margin;
                    oy = margin;
                } else if (anchor == QLatin1String("right")) {
                    // Боковая панель у правого края (центр уведомлений): по высоте
                    // окно уже равно снимку, поэтому верхний отступ = margin.
                    ox = img.width() - overlay.width() - margin;
                    oy = margin;
                } else if (anchor == QLatin1String("bottomCenter")) {
                    ox = (img.width() - overlay.width()) / 2;
                    oy = img.height() - overlay.height() - margin;
                }
                painter.drawImage(ox, oy, overlay);
            }
            painter.end();
            const bool ok = img.save(out);
            fprintf(stderr, "%s %s (%dx%d)\n", ok ? "saved" : "FAILED", qPrintable(out), img.width(), img.height());
            QCoreApplication::exit(ok ? 0 : 2);
        });
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [] { Store::instance()->flush(); });
    return app.exec();
}
