#include "inputsettings.h"

#include <QDir>
#include <QFile>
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

    // Проверка переключения раскладки и индикатора
    InputSettings *is = InputSettings::instance();
    is->reload();
    CHECK((is->layouts() == QStringList{ QStringLiteral("us"), QStringLiteral("ru") }));
    CHECK(is->currentLayoutCode() == QStringLiteral("EN"));
    is->nextLayout();
    CHECK(is->currentLayoutCode() == QStringLiteral("RU"));
    is->nextLayout();
    CHECK(is->currentLayoutCode() == QStringLiteral("EN"));

    return 0;
}
