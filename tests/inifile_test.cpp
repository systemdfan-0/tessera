#include "inifile.h"

#include <QCoreApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // INI-редактор: хвостовой комментарий, заголовок с комментарием, последняя дублирующая секция
    const QString commentIni = QStringLiteral(
        "[input] # header comment\n"
        "kb_repeat_delay = 400 # keep this comment\n");
    const QString commentUpdated = IniFile::updateSection(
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
    const QString duplicateUpdated = IniFile::updateSection(
        duplicateIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(duplicateUpdated.contains(QStringLiteral("kb_repeat_delay = 400")));
    CHECK(duplicateUpdated.contains(QStringLiteral("kb_repeat_delay = 250")));
    CHECK(!duplicateUpdated.contains(QStringLiteral("kb_repeat_delay = 500")));

    // CRLF и BOM сохраняются
    const QString crlfIni = QStringLiteral("[input]\r\nkb_repeat_delay = 400\r\n");
    const QString crlfUpdated = IniFile::updateSection(
        crlfIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(crlfUpdated.contains(QStringLiteral("kb_repeat_delay = 250\r\n")));
    const QString bomIni = QString(QChar(0xFEFF)) + QStringLiteral("[input]\nkb_repeat_delay = 400\n");
    const QString bomUpdated = IniFile::updateSection(
        bomIni, QStringLiteral("input"),
        { { QStringLiteral("kb_repeat_delay"), QStringLiteral("250") } });
    CHECK(bomUpdated.startsWith(QChar(0xFEFF)));

    // Разбор заголовков и значений: комментарии, повторы и порядок ключей
    QString section;
    CHECK(IniFile::parseHeaderLine(QStringLiteral(" [input] # comment"), &section));
    CHECK(section == QStringLiteral("input"));
    CHECK(!IniFile::parseHeaderLine(QStringLiteral("input = x"), &section));
    CHECK(IniFile::parseBool(QStringLiteral("yes"), false));
    CHECK(!IniFile::parseBool(QStringLiteral("0"), true));
    CHECK(IniFile::parseBool(QStringLiteral("unknown"), true));

    QStringList order;
    const auto values = IniFile::parseValues(
        QStringLiteral("[input]\n"
                       "xkb_layout = us,ru # layout\n"
                       "custom = \"a # b\"\n"
                       "xkb_layout = de\n"),
        &order);
    CHECK(values.value(QStringLiteral("input") + QLatin1Char('\x1f')
                       + QStringLiteral("xkb_layout")).value == QStringLiteral("de"));
    CHECK(values.value(QStringLiteral("input") + QLatin1Char('\x1f')
                       + QStringLiteral("custom")).value == QStringLiteral("\"a # b\""));
    CHECK((order == QStringList{ QStringLiteral("input") + QLatin1Char('\x1f')
                                     + QStringLiteral("xkb_layout"),
                                 QStringLiteral("input") + QLatin1Char('\x1f')
                                     + QStringLiteral("custom") }));
    CHECK(IniFile::hasSection(QStringLiteral("[input]\nkey = value\n"), QStringLiteral("input")));
    CHECK(!IniFile::hasSection(QStringLiteral("[core]\nkey = value\n"), QStringLiteral("input")));

    return 0;
}
