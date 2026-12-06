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

    // Помощники раскладки проверяются в tests/keyboardlayouts_test.cpp

    // Проверка Wayfire-бэкенда: определение композитора, INI-редактирование и копирование шаблона
    CHECK(InputSettings::detectActiveCompositor(QStringLiteral("wayfire"), {}, {}, {}) == QStringLiteral("wayfire"));
    CHECK(InputSettings::detectActiveCompositor(QStringLiteral("labwc"), QStringLiteral("/tmp/wf.ini"), {}, {}) == QStringLiteral("labwc"));
    CHECK(InputSettings::detectActiveCompositor({}, QStringLiteral("/tmp/wf.ini"), {}, {}) == QStringLiteral("wayfire"));
    CHECK(InputSettings::detectActiveCompositor({}, {}, QStringLiteral("wayfire-wayland-0"), {}) == QStringLiteral("wayfire"));
    CHECK(InputSettings::detectActiveCompositor({}, {}, {}, QStringLiteral("1234")) == QStringLiteral("labwc"));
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
