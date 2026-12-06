#include "inputsettings.h"

#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QTemporaryDir cfgHome;
    CHECK(cfgHome.isValid());
    qputenv("XDG_CONFIG_HOME", cfgHome.path().toUtf8());

    QGuiApplication app(argc, argv);

    // Короткие подписи для индикатора панели задач
    CHECK(InputSettings::layoutShortLabel(QStringLiteral("us")) == QStringLiteral("EN"));
    CHECK(InputSettings::layoutShortLabel(QStringLiteral("ru")) == QStringLiteral("RU"));
    CHECK(InputSettings::layoutShortLabel(QStringLiteral("ua")) == QStringLiteral("UK"));
    CHECK(InputSettings::layoutShortLabel(QStringLiteral("de")) == QStringLiteral("DE"));
    CHECK(InputSettings::layoutShortLabel(QStringLiteral("Russian")) == QStringLiteral("RU"));
    CHECK(InputSettings::layoutShortLabel(QStringLiteral("English (US)")) == QStringLiteral("EN"));
    CHECK(InputSettings::wayfireXkbGrpOptions(QStringLiteral("alt_shift+win_space"))
          == QStringLiteral("grp:alt_shift_toggle"));
    CHECK(InputSettings::wayfireXkbGrpOptions(QStringLiteral("win_space")).isEmpty());
    CHECK(InputSettings::wayfireXkbGrpOptions(QStringLiteral("ctrl_shift"))
          == QStringLiteral("grp:ctrl_shift_toggle"));
    CHECK(InputSettings::shortcutUsesWinSpace(QStringLiteral("alt_shift+win_space")));
    CHECK(!InputSettings::shortcutUsesWinSpace(QStringLiteral("alt_shift")));

    // Разбор и обновление environment с сохранением комментариев и чужих переменных
    const QString userEnvSample = QStringLiteral(
        "# Пользовательские переменные\n"
        "MOZ_ENABLE_WAYLAND=1\n"
        "XKB_DEFAULT_LAYOUT=us,ru\n"
        "XKB_DEFAULT_OPTIONS=caps:ctrl_modifier,grp:alt_shift_toggle,grp:win_space_toggle\n");
    const auto parsedEnv = InputSettings::parseEnvironmentText(userEnvSample);
    CHECK((parsedEnv.layouts == QStringList{ QStringLiteral("us"), QStringLiteral("ru") }));
    CHECK(parsedEnv.toggleShortcut == QStringLiteral("alt_shift+win_space"));

    const QString updatedEnv = InputSettings::updateEnvironmentText(
        userEnvSample,
        { QStringLiteral("us"), QStringLiteral("ru"), QStringLiteral("de") },
        QStringLiteral("ctrl_shift"),
        QStringLiteral("breeze"),
        32);
    CHECK(updatedEnv.contains(QStringLiteral("MOZ_ENABLE_WAYLAND=1")));
    CHECK(updatedEnv.contains(QStringLiteral("# Пользовательские переменные")));
    CHECK(updatedEnv.contains(QStringLiteral("XKB_DEFAULT_LAYOUT=us,ru,de")));
    CHECK(updatedEnv.contains(QStringLiteral("XKB_DEFAULT_OPTIONS=caps:ctrl_modifier,grp:ctrl_shift_toggle")));
    CHECK(updatedEnv.contains(QStringLiteral("XCURSOR_THEME=breeze")));
    CHECK(updatedEnv.contains(QStringLiteral("XCURSOR_SIZE=32")));

    const auto parsedCursorEnv = InputSettings::parseEnvironmentText(updatedEnv);
    CHECK(parsedCursorEnv.cursorTheme == QStringLiteral("breeze"));
    CHECK(parsedCursorEnv.cursorSize == 32);

    // Поиск тем курсоров в каталогах (только подкаталоги с cursors/)
    QTemporaryDir iconDir;
    CHECK(iconDir.isValid());
    QDir().mkpath(iconDir.filePath(QStringLiteral("Adwaita/cursors")));
    QDir().mkpath(iconDir.filePath(QStringLiteral("breeze-dark/cursors")));
    QDir().mkpath(iconDir.filePath(QStringLiteral("not-a-cursor-theme")));
    const QStringList discovered = InputSettings::discoverCursorThemes({ iconDir.path() });
    CHECK((discovered == QStringList{ QStringLiteral("Adwaita"), QStringLiteral("breeze-dark") }));

    // Разбор и обновление rc.xml с сохранением keybind и валидным XML
    const QString sampleRc = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<labwc_config>\n"
        "  <keyboard>\n"
        "    <keybind key=\"Super_L\" onRelease=\"yes\"><action name=\"Execute\" command=\"tessera-shell toggle\"/></keybind>\n"
        "  </keyboard>\n"
        "</labwc_config>\n");
    const QString updatedRc = InputSettings::updateRcXmlText(sampleRc, 280, 40, 0.35, true, false);
    CHECK(updatedRc.contains(QStringLiteral("Super_L")));

    QXmlStreamReader xr(updatedRc);
    while (!xr.atEnd()) xr.readNext();
    CHECK(!xr.hasError());

    const auto parsedRc = InputSettings::parseRcXmlText(updatedRc);
    CHECK(parsedRc.repeatDelay == 280);
    CHECK(parsedRc.repeatRate == 40);
    CHECK(qAbs(parsedRc.pointerSpeed - 0.35) < 0.01);
    CHECK(parsedRc.naturalScroll == true);
    CHECK(parsedRc.tapToClick == false);
    CHECK(parsedRc.windowDecorations == true);

    // Переключатель «Заголовки окон»: добавление и удаление правила без потери других windowRule
    const QString rcWithTesseraRule = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<labwc_config>\n"
        "  <keyboard>\n"
        "    <keybind key=\"W-Return\"><action name=\"Execute\" command=\"my-custom-term\"/></keybind>\n"
        "  </keyboard>\n"
        "  <windowRules>\n"
        "    <windowRule identifier=\"io.github.systemdfan.Tessera\" serverDecoration=\"no\" skipTaskbar=\"yes\" />\n"
        "  </windowRules>\n"
        "</labwc_config>\n");
    const QString noDecorRc = InputSettings::updateRcXmlText(rcWithTesseraRule, 400, 25, 0.0, false, true, false);
    CHECK(noDecorRc.contains(QStringLiteral("io.github.systemdfan.Tessera")));
    CHECK(noDecorRc.contains(QStringLiteral("identifier=\"*\" serverDecoration=\"no\"")));
    CHECK(!InputSettings::parseRcXmlText(noDecorRc).windowDecorations);
    QXmlStreamReader xrNoDec(noDecorRc);
    while (!xrNoDec.atEnd()) xrNoDec.readNext();
    CHECK(!xrNoDec.hasError());

    const QString restoredDecorRc = InputSettings::updateRcXmlText(noDecorRc, 400, 25, 0.0, false, true, true);
    CHECK(restoredDecorRc.contains(QStringLiteral("io.github.systemdfan.Tessera")));
    CHECK(!restoredDecorRc.contains(QStringLiteral("identifier=\"*\"")));
    CHECK(InputSettings::parseRcXmlText(restoredDecorRc).windowDecorations);
    QXmlStreamReader xrRestored(restoredDecorRc);
    while (!xrRestored.atEnd()) xrRestored.readNext();
    CHECK(!xrRestored.hasError());

    // Неразрушающая миграция новых keybind из системного rc.xml
    const QString sysRcSample = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<labwc_config>\n"
        "  <keyboard>\n"
        "    <keybind key=\"W-Return\"><action name=\"Execute\" command=\"default-term\"/></keybind>\n"
        "    <keybind key=\"Print\"><action name=\"Execute\" command=\"tessera-screenshot full\"/></keybind>\n"
        "    <keybind key=\"XF86Search\"><action name=\"Execute\" command=\"tessera-shell search\"/></keybind>\n"
        "  </keyboard>\n"
        "</labwc_config>\n");
    const QString migratedRc = InputSettings::migrateMissingKeybinds(rcWithTesseraRule, sysRcSample);
    CHECK(migratedRc.contains(QStringLiteral("my-custom-term")));
    CHECK(!migratedRc.contains(QStringLiteral("default-term")));
    CHECK(migratedRc.contains(QStringLiteral("tessera-screenshot full")));
    CHECK(migratedRc.contains(QStringLiteral("tessera-shell search")));
    CHECK(InputSettings::migrateMissingKeybinds(migratedRc, sysRcSample) == migratedRc);
    QXmlStreamReader xrMig(migratedRc);
    while (!xrMig.atEnd()) xrMig.readNext();
    CHECK(!xrMig.hasError());

    // Неразрушающая миграция <snapping> и <regions>
    const QString sysWithSnap = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<labwc_config>\n"
        "  <snapping><cornerRange>64</cornerRange></snapping>\n"
        "  <regions><region name=\"left-half\" x=\"0%\" y=\"0%\" width=\"50%\" height=\"100%\"/></regions>\n"
        "</labwc_config>\n");
    const QString secMig = InputSettings::migrateMissingSections(migratedRc, sysWithSnap);
    CHECK(secMig.contains(QStringLiteral("<snapping><cornerRange>64</cornerRange></snapping>")));
    CHECK(secMig.contains(QStringLiteral("<regions><region name=\"left-half\"")));
    CHECK(InputSettings::migrateMissingSections(secMig, sysWithSnap) == secMig);
    QXmlStreamReader xrSec(secMig);
    while (!xrSec.atEnd()) xrSec.readNext();
    CHECK(!xrSec.hasError());

    // Инициализация пользовательского каталога без перезаписи существующего environment
    QTemporaryDir sysDir;
    CHECK(sysDir.isValid());
    {
        QFile f(sysDir.filePath(QStringLiteral("rc.xml")));
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(sampleRc.toUtf8());
    }
    const QString userLabwc = cfgHome.filePath(QStringLiteral("tessera/labwc"));
    QDir().mkpath(userLabwc);
    {
        QFile envF(userLabwc + QStringLiteral("/environment"));
        CHECK(envF.open(QIODevice::WriteOnly));
        envF.write("XKB_DEFAULT_LAYOUT=us,ru\nXKB_DEFAULT_OPTIONS=grp:alt_shift_toggle,grp:win_space_toggle\n");
    }
    CHECK(InputSettings::ensureUserConfigDir(userLabwc, sysDir.path()));
    CHECK(QFileInfo::exists(userLabwc + QStringLiteral("/rc.xml")));
    {
        QFile envF(userLabwc + QStringLiteral("/environment"));
        CHECK(envF.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(envF.readAll()).contains(QStringLiteral("grp:win_space_toggle")));
    }

    // Проверка Wayfire-бэкенда: определение композитора, INI-редактирование и копирование шаблона
    CHECK(InputSettings::detectActiveCompositor(QStringLiteral("wayfire"), {}, {}, {}) == QStringLiteral("wayfire"));
    CHECK(InputSettings::detectActiveCompositor(QStringLiteral("labwc"), QStringLiteral("/tmp/wf.ini"), {}, {}) == QStringLiteral("labwc"));
    CHECK(InputSettings::detectActiveCompositor({}, QStringLiteral("/tmp/wf.ini"), {}, {}) == QStringLiteral("wayfire"));
    CHECK(InputSettings::detectActiveCompositor({}, {}, QStringLiteral("wayfire-wayland-0"), {}) == QStringLiteral("wayfire"));
    CHECK(InputSettings::detectActiveCompositor({}, {}, {}, QStringLiteral("1234")) == QStringLiteral("labwc"));

    const QString sampleWfIni = QStringLiteral(
        "# Пользовательский комментарий\n"
        "[core]\n"
        "plugins = animate command decoration\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n\n"
        "[input]\n"
        "xkb_layout = us,ru\n"
        "xkb_options = caps:ctrl_modifier,grp:alt_shift_toggle\n"
        "kb_repeat_delay = 400\n"
        "custom_option = keep_me\n\n"
        "[decoration]\n"
        "ignore_views = app_id equals \"io.github.systemdfan.Tessera\"\n\n"
        "[animate]\n"
        "open_animation = zoom\n"
        "close_animation = zoom\n");

    const QString updatedWfIni = InputSettings::updateWayfireIniText(
        sampleWfIni,
        { QStringLiteral("us"), QStringLiteral("de") },
        QStringLiteral("win_space"),
        250, 50, 0.40, true, false, false,
        QStringLiteral("breeze"), 32,
        QStringLiteral("simple"));

    CHECK(updatedWfIni.contains(QStringLiteral("# Пользовательский комментарий")));
    CHECK(updatedWfIni.contains(QStringLiteral("plugins = animate command decoration")));
    CHECK(updatedWfIni.contains(QStringLiteral("custom_option = keep_me")));
    CHECK(updatedWfIni.contains(QStringLiteral("xkb_layout = us,de")));
    CHECK(updatedWfIni.contains(QStringLiteral("xkb_options = caps:ctrl_modifier")));
    CHECK(!updatedWfIni.contains(QStringLiteral("grp:win_space_toggle")));
    CHECK(updatedWfIni.contains(QStringLiteral("binding_layout_next = <super> KEY_SPACE")));
    CHECK(updatedWfIni.contains(QStringLiteral("command_layout_next = tessera-shell layout-next")));
    CHECK(updatedWfIni.contains(QStringLiteral("cursor_theme = breeze")));
    CHECK(updatedWfIni.contains(QStringLiteral("cursor_size = 32")));
    CHECK(updatedWfIni.contains(QStringLiteral("ignore_views = all")));
    CHECK(updatedWfIni.contains(QStringLiteral("open_animation = fade")));
    CHECK(updatedWfIni.contains(QStringLiteral("zoom_enabled_for = !(")));
    CHECK(updatedWfIni.contains(QStringLiteral("zoom_duration = 0ms")));

    const auto parsedWf = InputSettings::parseWayfireIniText(updatedWfIni);
    CHECK((parsedWf.env.layouts == QStringList{ QStringLiteral("us"), QStringLiteral("de") }));
    CHECK(parsedWf.env.toggleShortcut == QStringLiteral("win_space"));
    CHECK(parsedWf.env.cursorTheme == QStringLiteral("breeze"));
    CHECK(parsedWf.env.cursorSize == 32);
    CHECK(parsedWf.rc.repeatDelay == 250);
    CHECK(parsedWf.rc.repeatRate == 50);
    CHECK(qAbs(parsedWf.rc.pointerSpeed - 0.40) < 0.01);
    CHECK(parsedWf.rc.naturalScroll == true);
    CHECK(parsedWf.rc.tapToClick == false);
    CHECK(parsedWf.rc.windowDecorations == false);
    CHECK(parsedWf.windowAnimations == QStringLiteral("simple"));

    // Комбинация «Alt+Shift + Win+Space» восстанавливается из xkb_options и [command]
    const QString comboWfIni = QStringLiteral(
        "[input]\n"
        "xkb_layout = us,ru\n"
        "xkb_options = grp:alt_shift_toggle\n\n"
        "[command]\n"
        "binding_layout_next = <super> KEY_SPACE\n"
        "command_layout_next = tessera-shell layout-next\n");
    CHECK(InputSettings::parseWayfireIniText(comboWfIni).env.toggleShortcut
          == QStringLiteral("alt_shift+win_space"));

    const QString offWfIni = InputSettings::updateWayfireIniText(
        updatedWfIni, { QStringLiteral("us") }, QStringLiteral("alt_shift"),
        400, 25, 0.0, false, true, true, QStringLiteral("default"), 24, QStringLiteral("off"));
    const auto parsedOff = InputSettings::parseWayfireIniText(offWfIni);
    CHECK(parsedOff.windowAnimations == QStringLiteral("off"));
    CHECK(parsedOff.rc.windowDecorations == true);

    // ignore_views: Wayfire принимает all/none, а не "*"
    const QString noDecorWf = InputSettings::updateWayfireIniText(
        offWfIni, { QStringLiteral("us") }, QStringLiteral("alt_shift"),
        400, 25, 0.0, false, true, false, QStringLiteral("default"), 24, QStringLiteral("normal"));
    CHECK(noDecorWf.contains(QStringLiteral("ignore_views = all")));
    CHECK(!InputSettings::parseWayfireIniText(noDecorWf).rc.windowDecorations);
    const QString decorWf = InputSettings::updateWayfireIniText(
        noDecorWf, { QStringLiteral("us") }, QStringLiteral("alt_shift"),
        400, 25, 0.0, false, true, true, QStringLiteral("default"), 24, QStringLiteral("normal"));
    CHECK(decorWf.contains(QStringLiteral("ignore_views = app_id equals")));
    CHECK(InputSettings::parseWayfireIniText(decorWf).rc.windowDecorations);

    // Мышь и тачпад независимы: сохранение тачпада не трогает мышь.
    const QString devicesIni = QStringLiteral(
        "[core]\n"
        "plugins = animate command decoration\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n\n"
        "[input]\n"
        "mouse_cursor_speed = 0.80\n"
        "mouse_natural_scroll = true\n"
        "touchpad_cursor_speed = -0.40\n"
        "natural_scroll = false\n");
    const auto parsedDevices = InputSettings::parseWayfireIniText(devicesIni);
    CHECK(parsedDevices.hasMousePointerSpeed);
    CHECK(qAbs(parsedDevices.mousePointerSpeed - 0.80) < 0.01);
    CHECK(parsedDevices.hasTouchpadPointerSpeed);
    CHECK(qAbs(parsedDevices.touchpadPointerSpeed + 0.40) < 0.01);
    CHECK(parsedDevices.hasMouseNaturalScroll == true);
    CHECK(parsedDevices.mouseNaturalScroll == true);
    CHECK(parsedDevices.hasTouchpadNaturalScroll == true);
    CHECK(parsedDevices.touchpadNaturalScroll == false);

    const QString touchpadSaved = InputSettings::updateWayfireIniText(
        devicesIni, { QStringLiteral("us") }, QStringLiteral("alt_shift"),
        400, 25, 0.0, true, true, true, QStringLiteral("default"), 24,
        QStringLiteral("normal"), QStringLiteral("touchpad"));
    CHECK(touchpadSaved.contains(QStringLiteral("mouse_cursor_speed = 0.80")));
    CHECK(touchpadSaved.contains(QStringLiteral("mouse_natural_scroll = true")));
    CHECK(touchpadSaved.contains(QStringLiteral("touchpad_cursor_speed = 0.00")));
    CHECK(touchpadSaved.contains(QStringLiteral("natural_scroll = true")));

    const QString mouseSaved = InputSettings::updateWayfireIniText(
        devicesIni, { QStringLiteral("us") }, QStringLiteral("alt_shift"),
        400, 25, 0.0, false, true, true, QStringLiteral("default"), 24,
        QStringLiteral("normal"), QStringLiteral("mouse"));
    CHECK(mouseSaved.contains(QStringLiteral("mouse_cursor_speed = 0.00")));
    CHECK(mouseSaved.contains(QStringLiteral("mouse_natural_scroll = false")));
    CHECK(mouseSaved.contains(QStringLiteral("touchpad_cursor_speed = -0.40")));
    CHECK(mouseSaved.contains(QStringLiteral("natural_scroll = false")));

    // INI-редактор: хвостовой комментарий, заголовок с комментарием, последняя дублирующая секция
    const QString commentIni = QStringLiteral(
        "[input] # header comment\n"
        "kb_repeat_delay = 400 # keep this comment\n");
    const QString commentUpdated = InputSettings::updateWayfireIniSection(
        commentIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(commentUpdated.contains(QStringLiteral("[input] # header comment")));
    CHECK(commentUpdated.contains(QStringLiteral("kb_repeat_delay = 250 # keep this comment")));
    CHECK(commentUpdated.count(QStringLiteral("[input]")) == 1);

    const QString duplicateIni = QStringLiteral(
        "[input]\n"
        "kb_repeat_delay = 400\n"
        "[core]\n"
        "plugins = animate\n"
        "[input]\n"
        "kb_repeat_delay = 500\n");
    const QString duplicateUpdated = InputSettings::updateWayfireIniSection(
        duplicateIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(duplicateUpdated.contains(QStringLiteral("kb_repeat_delay = 400")));
    CHECK(duplicateUpdated.contains(QStringLiteral("kb_repeat_delay = 250")));
    CHECK(!duplicateUpdated.contains(QStringLiteral("kb_repeat_delay = 500")));

    // CRLF и BOM сохраняются
    const QString crlfIni = QStringLiteral("[input]\r\nkb_repeat_delay = 400\r\n");
    const QString crlfUpdated = InputSettings::updateWayfireIniSection(
        crlfIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(crlfUpdated.contains(QStringLiteral("kb_repeat_delay = 250\r\n")));
    const QString bomIni = QString(QChar(0xFEFF)) + QStringLiteral("[input]\nkb_repeat_delay = 400\n");
    const QString bomUpdated = InputSettings::updateWayfireIniSection(
        bomIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(bomUpdated.startsWith(QChar(0xFEFF)));

    // Восстановление пользовательского wayfire.ini только из системного шаблона
    QTemporaryDir wfDir;
    CHECK(wfDir.isValid());
    const QString wfUser = wfDir.filePath(QStringLiteral("wayfire.ini"));
    const QString wfSystem = wfDir.filePath(QStringLiteral("system.ini"));
    CHECK(!InputSettings::ensureUserWayfireIni(wfUser, wfSystem));
    CHECK(!QFileInfo::exists(wfUser));

    {
        QFile f(wfSystem);
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(sampleWfIni.toUtf8());
    }
    CHECK(InputSettings::ensureUserWayfireIni(wfUser, wfSystem));
    CHECK(QFileInfo::exists(wfUser));
    CHECK(QFileInfo::exists(wfUser + QStringLiteral(".broken")) == false);

    {
        QFile f(wfUser);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[core]\nplugins = animate\n");
    }
    CHECK(InputSettings::ensureUserWayfireIni(wfUser, wfSystem));
    CHECK(QFileInfo::exists(wfUser + QStringLiteral(".broken")));
    {
        QFile f(wfUser);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(f.readAll()).contains(QStringLiteral("[autostart]")));
    }

    // Повреждённый UTF-8 не переписываем
    {
        QFile f(wfUser);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray invalidUtf8 = QByteArray("[core]\n") + char(0xff) + "\n[autostart]\n";
        f.write(invalidUtf8);
    }
    CHECK(!InputSettings::ensureUserWayfireIni(wfUser, wfSystem));
    {
        QFile f(wfUser);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll().contains(char(0xff)));
    }
    CHECK(InputSettings::wayfireIniUsable(sampleWfIni));
    CHECK(!InputSettings::wayfireIniUsable(QStringLiteral("[core]\nplugins = animate\n")));

    const QString userWfPath = cfgHome.filePath(QStringLiteral("tessera/wayfire.ini"));
    const QString sysWfPath = sysDir.filePath(QStringLiteral("wayfire.ini"));
    {
        QFile f(sysWfPath);
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(sampleWfIni.toUtf8());
    }
    CHECK(InputSettings::ensureUserWayfireIni(userWfPath, sysWfPath));
    CHECK(QFileInfo::exists(userWfPath));

    // Версионированная миграция: старый файл без маркера переносит только
    // пользовательские ключи, а плагины/новые биндинги берёт из шаблона.
    const QString sysV3Ini = QStringLiteral(
        "# Системный шаблон\n"
        "# tessera-config-version = 3\n\n"
        "[core]\n"
        "plugins = animate command decoration idle ipc\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n\n"
        "[input]\n"
        "xkb_layout = us\n"
        "xkb_options = grp:alt_shift_toggle\n\n"
        "[decoration]\n"
        "ignore_views = app_id equals \"io.github.systemdfan.Tessera\"\n\n"
        "[animate]\n"
        "open_animation = zoom\n"
        "close_animation = zoom\n\n"
        "[command]\n"
        "binding_glance = <super> KEY_G\n"
        "binding_layout_next = <super> KEY_SPACE\n");
    CHECK(InputSettings::wayfireConfigVersion(sysV3Ini) == 3);
    CHECK(InputSettings::wayfireConfigVersion(QStringLiteral("[core]\nplugins = animate\n")) == 0);

    // Служебные ключи [animate] не управляются пользователем: они выводятся
    // из режима анимации при сохранении и при миграции.
    const QStringList derivedAnimateKeys = {
        QStringLiteral("enabled_for"), QStringLiteral("duration"),
        QStringLiteral("fade_enabled_for"), QStringLiteral("fade_duration"),
        QStringLiteral("zoom_enabled_for"), QStringLiteral("zoom_duration"),
        QStringLiteral("fire_enabled_for")
    };
    for (const auto &entry : InputSettings::managedWayfireKeys()) {
        if (entry.first == QLatin1String("animate"))
            CHECK(!derivedAnimateKeys.contains(entry.second));
    }

    const QString oldUserIni = QStringLiteral(
        "# Старый пользовательский файл без маркера\n"
        "[core]\n"
        "plugins = animate command decoration my-plugin\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec old-shell'\n"
        "2_custom = custom-autostart\n\n"
        "[input]\n"
        "xkb_layout = de,ru\n"
        "xkb_options = caps:ctrl_modifier,grp:alt_shift_toggle\n"
        "custom_option = keep_me\n\n"
        "[decoration]\n"
        "ignore_views = all\n\n"
        "[custom]\n"
        "foo = bar\n\n"
        "[command]\n"
        "binding_glance = <super> KEY_OLD\n"
        "binding_custom = <super> KEY_X\n"
        "command_custom = my-command\n\n"
        "[animate]\n"
        "open_animation = fade\n"
        "close_animation = fade\n"
        "duration = 999ms\n"
        "enabled_for = all\n"
        "fire_enabled_for = all\n");

    {
        // До v3 Super+Space жил в XKB; после миграции он только в [command], без двойного переключения.
        const QString oldWinSpace = QStringLiteral(
            "[core]\nplugins = autostart command\n[autostart]\nx = y\n"
            "[input]\nxkb_layout = us,ru\nxkb_options = grp:win_space_toggle,caps:escape\n");
        const QString rebased = InputSettings::rebaseWayfireIni(oldWinSpace, sysV3Ini);
        CHECK(!rebased.contains(QStringLiteral("grp:win_space_toggle")));
        CHECK(rebased.contains(QStringLiteral("caps:escape")));
        CHECK(rebased.contains(QStringLiteral("binding_layout_next = <super> KEY_SPACE")));
        const QString oldAltShift = QStringLiteral(
            "[core]\nplugins = autostart command\n[autostart]\nx = y\n"
            "[input]\nxkb_options = grp:alt_shift_toggle\n");
        const QString rebased2 = InputSettings::rebaseWayfireIni(oldAltShift, sysV3Ini);
        CHECK(rebased2.contains(QStringLiteral("xkb_options = grp:alt_shift_toggle")));
        CHECK(rebased2.contains(QStringLiteral("binding_layout_next = none")));

        // Режим off тоже пересобирает matcher'ы из режима, а не тащит старые.
        const QString oldOff = QStringLiteral(
            "[core]\nplugins = autostart command\n[autostart]\nx = y\n"
            "[animate]\nopen_animation = none\nclose_animation = none\n"
            "duration = 999ms\nenabled_for = all\nfire_enabled_for = all\n");
        const QString rebasedOff = InputSettings::rebaseWayfireIni(oldOff, sysV3Ini);
        CHECK(rebasedOff.contains(QStringLiteral("open_animation = none")));
        CHECK(rebasedOff.contains(QStringLiteral("close_animation = none")));
        CHECK(rebasedOff.contains(QStringLiteral("enabled_for = all")));
        CHECK(rebasedOff.contains(QStringLiteral("fire_enabled_for = none")));
        CHECK(!rebasedOff.contains(QStringLiteral("999ms")));
    }

    QTemporaryDir migDir;
    CHECK(migDir.isValid());
    const QString migUser = migDir.filePath(QStringLiteral("wayfire.ini"));
    const QString migSystem = migDir.filePath(QStringLiteral("system-wayfire.ini"));
    {
        QFile f(migSystem);
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(sysV3Ini.toUtf8());
    }
    {
        QFile f(migUser);
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(oldUserIni.toUtf8());
    }

    {
        const auto migrated = InputSettings::migrateUserWayfireIni(migUser, migSystem);
        CHECK(migrated.ok());
        CHECK(migrated.action == InputSettings::WayfireMigrationAction::Migrated);
        CHECK(migrated.oldVersion == 0);
        CHECK(migrated.newVersion == 3);
        CHECK(migrated.backupPath == migUser + QStringLiteral(".bak-0"));
        CHECK(QFileInfo::exists(migrated.backupPath));

        QFile uf(migUser);
        CHECK(uf.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(uf.readAll());
        CHECK(text.contains(QStringLiteral("tessera-config-version = 3")));
        // Новые плагины и биндинги пришли из системного шаблона, а
        // пользовательский плагин добавлен к набору шаблона.
        CHECK(text.contains(QStringLiteral("plugins = animate command decoration idle ipc my-plugin")));
        CHECK(text.contains(QStringLiteral("binding_glance = <super> KEY_G")));
        // Пользовательские значения управляемых ключей сохранены.
        CHECK(text.contains(QStringLiteral("xkb_layout = de,ru")));
        CHECK(text.contains(QStringLiteral("xkb_options = caps:ctrl_modifier,grp:alt_shift_toggle")));
        CHECK(text.contains(QStringLiteral("ignore_views = all")));
        CHECK(text.contains(QStringLiteral("open_animation = fade")));
        CHECK(text.contains(QStringLiteral("close_animation = fade")));
        // Реализация анимации пересобрана из режима simple, а не скопирована.
        CHECK(text.contains(QStringLiteral("duration = 120ms linear")));
        CHECK(text.contains(QStringLiteral("fire_enabled_for = none")));
        CHECK(!text.contains(QStringLiteral("999ms")));
        CHECK(!text.contains(QStringLiteral("enabled_for = all")));
        // Неуправляемые пользовательские ключи и секции теперь переносятся.
        CHECK(text.contains(QStringLiteral("custom_option = keep_me")));
        CHECK(text.contains(QStringLiteral("2_custom = custom-autostart")));
        CHECK(text.contains(QStringLiteral("binding_custom = <super> KEY_X")));
        CHECK(text.contains(QStringLiteral("command_custom = my-command")));
        CHECK(text.contains(QStringLiteral("[custom]")));
        CHECK(text.contains(QStringLiteral("foo = bar")));
        // Изменённый ключ, который есть в новом шаблоне, заменяется шаблонным.
        CHECK(!text.contains(QStringLiteral("KEY_OLD")));
        CHECK(!text.contains(QStringLiteral("old-shell")));
        CHECK(InputSettings::wayfireIniUsable(text));

        QFile bf(migrated.backupPath);
        CHECK(bf.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(bf.readAll()) == oldUserIni);
    }

    // Равная версия: файл не трогаем и резервную копию не создаём.
    {
        QString equalUser = sysV3Ini;
        equalUser += QStringLiteral("custom_key = untouched\n");
        QFile f(migUser);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(equalUser.toUtf8());
        f.close();

        const auto same = InputSettings::migrateUserWayfireIni(migUser, migSystem);
        CHECK(same.ok());
        CHECK(same.action == InputSettings::WayfireMigrationAction::Unchanged);
        CHECK(!QFileInfo::exists(migUser + QStringLiteral(".bak-3")));

        QFile uf(migUser);
        CHECK(uf.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(uf.readAll()) == equalUser);
    }

    // Отсутствующий пользовательский файл копируется из шаблона.
    {
        const QString missingUser = migDir.filePath(QStringLiteral("missing/wayfire.ini"));
        const auto seeded = InputSettings::migrateUserWayfireIni(missingUser, migSystem);
        CHECK(seeded.ok());
        CHECK(seeded.action == InputSettings::WayfireMigrationAction::Seeded);
        CHECK(QFileInfo::exists(missingUser));
        QFile uf(missingUser);
        CHECK(uf.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(uf.readAll()) == sysV3Ini);
    }

    // Нерабочий (обрезанный) файл сохраняется в .broken и заменяется шаблоном.
    {
        const QString brokenUser = migDir.filePath(QStringLiteral("broken-wayfire.ini"));
        const QString brokenText = QStringLiteral("[core]\nplugins = animate\n");
        QFile f(brokenUser);
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(brokenText.toUtf8());
        f.close();

        const auto repaired = InputSettings::migrateUserWayfireIni(brokenUser, migSystem);
        CHECK(repaired.ok());
        CHECK(repaired.action == InputSettings::WayfireMigrationAction::Repaired);
        CHECK(repaired.backupPath == brokenUser + QStringLiteral(".broken"));
        CHECK(QFileInfo::exists(repaired.backupPath));
        QFile uf(brokenUser);
        CHECK(uf.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(uf.readAll());
        CHECK(text == sysV3Ini);
        CHECK(InputSettings::wayfireIniUsable(text));
    }

    // task#25: плагин tessera-decor, откат на decoration и синхронизация акцента.

    // Новая секция выбирается по списку плагинов: старые файлы пишут в
    // [decoration], новые — в [tessera-decor].
    const QString tesseraDecorIni = QStringLiteral(
        "[core]\n"
        "plugins = animate command tessera-decor\n\n"
        "[tessera-decor]\n"
        "ignore_views = all\n");
    CHECK(InputSettings::wayfireDecorSection(tesseraDecorIni) == QStringLiteral("tessera-decor"));
    CHECK(InputSettings::wayfireDecorSection(sampleWfIni) == QStringLiteral("decoration"));

    const auto pluginInstalled = [](const QString &) { return true; };
    const auto pluginMissing = [](const QString &) { return false; };
    CHECK(InputSettings::tesseraDecorPluginInstalled(pluginInstalled));
    CHECK(!InputSettings::tesseraDecorPluginInstalled(pluginMissing));

    // Шаблон v8 (tessera-decor) и старый пользовательский файл v7 (decoration).
    const QString sysV8Ini = QStringLiteral(
        "# tessera-config-version = 8\n\n"
        "[core]\n"
        "plugins = animate command tessera-decor idle ipc\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n\n"
        "[tessera-decor]\n"
        "accent_color = \\#1BA1E2FF\n"
        "ignore_views = app_id equals \"io.github.systemdfan.Tessera\"\n\n"
        "[animate]\n"
        "open_animation = zoom\n"
        "close_animation = zoom\n");
    const QString oldDecorIni = QStringLiteral(
        "[core]\n"
        "plugins = animate command decoration my-plugin\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec old-shell'\n\n"
        "[decoration]\n"
        "ignore_views = all\n"
        "font_scale = 0.5\n");

    // Плагин установлен: секция и плагин остаются tessera-decor, decoration
    // из старого файла не подмешивается (два декоратора конфликтуют).
    const QString rebasedV8 = InputSettings::rebaseWayfireIni(oldDecorIni, sysV8Ini,
                                                             pluginInstalled);
    CHECK(InputSettings::wayfireDecorSection(rebasedV8) == QStringLiteral("tessera-decor"));
    CHECK(rebasedV8.contains(QStringLiteral("tessera-decor")));
    CHECK(!rebasedV8.contains(QStringLiteral("[decoration]")));
    CHECK(rebasedV8.contains(QStringLiteral("ignore_views = all")));
    CHECK(rebasedV8.contains(QStringLiteral("my-plugin")));
    CHECK(rebasedV8.contains(QStringLiteral("tessera-config-version = 8")));

    // Плагина нет: plugins откатывается на decoration, секция переименована,
    // ignore_views сохраняется.
    const QString rebasedFallback = InputSettings::rebaseWayfireIni(oldDecorIni, sysV8Ini,
                                                                    pluginMissing);
    CHECK(InputSettings::wayfireDecorSection(rebasedFallback) == QStringLiteral("decoration"));
    CHECK(!rebasedFallback.contains(QStringLiteral("tessera-decor")));
    CHECK(rebasedFallback.contains(QStringLiteral("[decoration]")));
    CHECK(rebasedFallback.contains(QStringLiteral("ignore_views = all")));
    CHECK(rebasedFallback.contains(QStringLiteral("decoration")));

    // Прямой посев системного шаблона тоже учитывает наличие плагина.
    CHECK(InputSettings::applyDecorFallback(sysV8Ini, pluginInstalled) == sysV8Ini);
    const QString seededFallback = InputSettings::applyDecorFallback(sysV8Ini, pluginMissing);
    CHECK(InputSettings::wayfireDecorSection(seededFallback) == QStringLiteral("decoration"));
    CHECK(!seededFallback.contains(QStringLiteral("tessera-decor")));

    // task#29: без libtessera-snap.so плагин убирается из plugins.
    // task#31: старые Super+стрелки не возвращаем — у grid/wm-actions нет
    // ignore_views, и они развернули бы или свернули открытый Пуск. Остаются
    // только безопасные KP4/KP6 и Alt+F10.
    const QString snapIni = QStringLiteral(
        "[core]\n"
        "plugins = grid tessera-decor tessera-snap wm-actions\n\n"
        "[wm-actions]\n"
        "toggle_maximize = <alt> KEY_F10\n"
        "minimize = none\n\n"
        "[grid]\n"
        "slot_l = <super> KEY_KP4\n"
        "slot_r = <super> KEY_KP6\n\n"
        "[tessera-snap]\n"
        "left = <super> KEY_LEFT\n");
    CHECK(InputSettings::applySnapFallback(snapIni, pluginInstalled) == snapIni);
    CHECK(InputSettings::applyDecorFallback(snapIni, pluginInstalled) == snapIni);
    const QString snapFallback = InputSettings::applySnapFallback(snapIni, pluginMissing);
    CHECK(snapFallback.contains(QStringLiteral("plugins = grid tessera-decor wm-actions")));
    CHECK(snapFallback.contains(QStringLiteral("slot_l = <super> KEY_KP4")));
    CHECK(snapFallback.contains(QStringLiteral("slot_r = <super> KEY_KP6")));
    CHECK(snapFallback.contains(QStringLiteral("toggle_maximize = <alt> KEY_F10")));
    CHECK(snapFallback.contains(QStringLiteral("minimize = none")));
    // Опасные Super+стрелки в откате не появляются (task#31).
    CHECK(!snapFallback.contains(QStringLiteral("slot_l = <super> KEY_LEFT")));
    CHECK(!snapFallback.contains(QStringLiteral("slot_r = <super> KEY_RIGHT")));
    CHECK(!snapFallback.contains(QStringLiteral("toggle_maximize = <super> KEY_UP")));
    CHECK(!snapFallback.contains(QStringLiteral("minimize = <super> KEY_DOWN")));
    CHECK(InputSettings::applySnapFallback(snapFallback, pluginMissing) == snapFallback);
    // Файл без tessera-snap не трогаем.
    CHECK(InputSettings::applySnapFallback(sysV8Ini, pluginMissing) == sysV8Ini);
    // Общий откат (decor и snap отсутствуют) делает оба шага.
    const QString bothFallback = InputSettings::applyDecorFallback(snapIni, pluginMissing);
    CHECK(!bothFallback.contains(QStringLiteral("tessera-snap ")));
    CHECK(bothFallback.contains(QStringLiteral("decoration")));
    CHECK(bothFallback.contains(QStringLiteral("minimize = none")));

    // Сохранение настроек пишет ignore_views в активную секцию.
    const QString tesseraSaved = InputSettings::updateWayfireIniText(
        tesseraDecorIni, { QStringLiteral("us") }, QStringLiteral("alt_shift"),
        400, 25, 0.0, false, true, false, QStringLiteral("default"), 24,
        QStringLiteral("normal"));
    CHECK(tesseraSaved.contains(QStringLiteral("[tessera-decor]")));
    CHECK(!tesseraSaved.contains(QStringLiteral("[decoration]")));
    CHECK(tesseraSaved.contains(QStringLiteral("ignore_views = all")));
    CHECK(!InputSettings::parseWayfireIniText(tesseraSaved).rc.windowDecorations);

    // Синхронизация акцента: accent_color и приглушённый active_color,
    // повторный вызов с тем же цветом не перезаписывает файл.
    const QString decorCfg = wfDir.filePath(QStringLiteral("tessera-decor.ini"));
    {
        QFile f(decorCfg);
        CHECK(f.open(QIODevice::WriteOnly));
        f.write(tesseraDecorIni.toUtf8());
    }
    CHECK(InputSettings::syncWayfireDecorIni(decorCfg, QColor(QStringLiteral("#FA6800"))));
    QString decorText;
    {
        QFile f(decorCfg);
        CHECK(f.open(QIODevice::ReadOnly));
        decorText = QString::fromUtf8(f.readAll());
    }
    CHECK(decorText.contains(QStringLiteral("accent_color = \\#fa6800ff")));
    CHECK(decorText.contains(QStringLiteral("active_color = \\#")));
    const QColor expectedActive = QColor::fromHslF(
        QColor(QStringLiteral("#FA6800")).hslHueF(),
        qMin(0.12, QColor(QStringLiteral("#FA6800")).hslSaturationF() * 0.18),
        0.17, 1.0);
    CHECK(decorText.contains(QStringLiteral("active_color = \\#%1ff")
                                 .arg(expectedActive.name(QColor::HexRgb).mid(1))));
    const QDateTime firstWrite = QFileInfo(decorCfg).lastModified();
    CHECK(InputSettings::syncWayfireDecorIni(decorCfg, QColor(QStringLiteral("#FA6800"))));
    CHECK(QFileInfo(decorCfg).lastModified() == firstWrite);
    {
        QFile f(decorCfg);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(f.readAll()) == decorText);
    }

    // task#35: клавиши мультимедиа переехали на tessera-shell + OSD. Старые
    // command_* из шаблона v11 заменяются значениями нового шаблона, а
    // пользовательские биндинги, которых нет в шаблоне, сохраняются.
    const QString sysV12Ini = QStringLiteral(
        "# tessera-config-version = 12\n\n"
        "[core]\n"
        "plugins = animate command tessera-decor idle ipc\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n\n"
        "[tessera-decor]\n"
        "ignore_views = app_id equals \"io.github.systemdfan.Tessera\"\n\n"
        "[animate]\n"
        "open_animation = zoom\n"
        "close_animation = zoom\n\n"
        "[command]\n"
        "repeatable_binding_vol_up = KEY_VOLUMEUP\n"
        "command_vol_up = tessera-shell volume-up\n"
        "binding_vol_mute = KEY_MUTE\n"
        "command_vol_mute = tessera-shell mute\n"
        "binding_mic_mute = KEY_MICMUTE\n"
        "command_mic_mute = tessera-shell mic-mute\n"
        "repeatable_binding_bri_up = KEY_BRIGHTNESSUP\n"
        "command_bri_up = tessera-shell brightness-up\n");
    const QString oldUserV11 = QStringLiteral(
        "[core]\n"
        "plugins = animate command decoration tessera-decor idle ipc\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n\n"
        "[tessera-decor]\n"
        "ignore_views = app_id equals \"io.github.systemdfan.Tessera\"\n\n"
        "[animate]\n"
        "open_animation = zoom\n"
        "close_animation = zoom\n\n"
        "[command]\n"
        "repeatable_binding_vol_up = KEY_VOLUMEUP\n"
        "command_vol_up = sh -c 'command -v wpctl >/dev/null 2>&1 && wpctl set-volume -l 1.0 @DEFAULT_AUDIO_SINK@ 5%+'\n"
        "binding_vol_mute = KEY_MUTE\n"
        "command_vol_mute = sh -c 'command -v wpctl >/dev/null 2>&1 && wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle'\n"
        "binding_custom = <super> KEY_X\n"
        "command_custom = my-command\n");
    const QString rebasedV12 = InputSettings::rebaseWayfireIni(oldUserV11, sysV12Ini,
                                                               pluginInstalled);
    // Ключ есть в шаблоне v12 — побеждает шаблонное значение.
    CHECK(rebasedV12.contains(QStringLiteral("command_vol_up = tessera-shell volume-up")));
    CHECK(!rebasedV12.contains(QStringLiteral("wpctl set-volume")));
    CHECK(rebasedV12.contains(QStringLiteral("command_vol_mute = tessera-shell mute")));
    // Новый ключ шаблона появляется, даже если пользователь его не имел.
    CHECK(rebasedV12.contains(QStringLiteral("command_mic_mute = tessera-shell mic-mute")));
    CHECK(rebasedV12.contains(QStringLiteral("command_bri_up = tessera-shell brightness-up")));
    CHECK(rebasedV12.contains(QStringLiteral("tessera-config-version = 12")));
    // Незнакомый пользовательский биндинг не теряется.
    CHECK(rebasedV12.contains(QStringLiteral("binding_custom = <super> KEY_X")));
    CHECK(rebasedV12.contains(QStringLiteral("command_custom = my-command")));

    // task#36: шаблон v13 добавляет [command] для центра уведомлений. Новые
    // ключи появляются у пользователя, а старые пользовательские сохраняются.
    QString sysV13Ini = sysV12Ini;
    sysV13Ini.replace(QStringLiteral("# tessera-config-version = 12"),
                      QStringLiteral("# tessera-config-version = 13"));
    sysV13Ini.replace(QStringLiteral("binding_vol_mute = KEY_MUTE"),
                      QStringLiteral("binding_notifications = <super> KEY_N\n"
                                     "command_notifications = tessera-shell notifications\n"
                                     "binding_vol_mute = KEY_MUTE"));
    const QString rebasedV13 = InputSettings::rebaseWayfireIni(oldUserV11, sysV13Ini,
                                                               pluginInstalled);
    CHECK(rebasedV13.contains(QStringLiteral("binding_notifications = <super> KEY_N")));
    CHECK(rebasedV13.contains(QStringLiteral("command_notifications = tessera-shell notifications")));
    CHECK(rebasedV13.contains(QStringLiteral("tessera-config-version = 13")));
    CHECK(rebasedV13.contains(QStringLiteral("binding_custom = <super> KEY_X")));
    CHECK(rebasedV13.contains(QStringLiteral("command_custom = my-command")));

    // Проверка переключения раскладки и индикатора
    InputSettings *is = InputSettings::instance();    is->reload();
    CHECK((is->layouts() == QStringList{ QStringLiteral("us"), QStringLiteral("ru") }));
    CHECK(is->currentLayoutCode() == QStringLiteral("EN"));
    is->nextLayout();
    CHECK(is->currentLayoutCode() == QStringLiteral("RU"));
    is->nextLayout();
    CHECK(is->currentLayoutCode() == QStringLiteral("EN"));

    return 0;
}
