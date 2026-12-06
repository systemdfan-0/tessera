#pragma once
#include <QHash>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

// Общие помощники для текстовых файлов и INI-конфигов (Wayfire, labwc,
// пользовательские настройки). Ничего не знают про конкретный композитор.
namespace IniFile {

QString readText(const QString &path);
// Читает файл как UTF-8 и сообщает, была ли кодировка корректной.
bool readTextChecked(const QString &path, QString *text, bool *validUtf8 = nullptr);
// QSaveFile пишет во временный файл в том же каталоге и переименовывает его.
bool writeAtomic(const QString &path, const QString &content, QString *error = nullptr);
bool writeText(const QString &path, const QString &content);

bool parseBool(const QString &raw, bool fallback);
// Разбирает заголовок вида "[section]" и "[section] # comment".
bool parseHeaderLine(const QString &line, QString *section);
// Позиция начала комментария в строке INI с учётом кавычек и экранирования.
int commentStart(const QString &line);
// Сохраняет «хвост» заменяемой строки: пробелы и комментарий после значения.
QString lineSuffix(const QString &line);
QString stripLineEnding(const QString &line);
bool hasSection(const QString &ini, const QString &name);

struct Value {
    QString section;         // имя в нижнем регистре — для поиска/сравнения
    QString sectionOriginal; // как записано в файле, например output:eDP-1
    QString key;
    QString value;
};

// Последнее значение каждого ключа (Wayfire читает последнюю секцию/ключ).
QHash<QString, Value> parseValues(const QString &ini, QStringList *order = nullptr);

// Ставит набор ключей в секцию, сохраняя комментарии, CRLF и BOM.
QString updateSection(const QString &existingIni,
                      const QString &section,
                      const QList<QPair<QString, QString>> &updates);

} // namespace IniFile
