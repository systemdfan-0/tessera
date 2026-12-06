#include "inifile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QStringDecoder>

namespace IniFile {

QString readText(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

// Читает файл как UTF-8 и сообщает, была ли кодировка корректной.
// Повреждённый UTF-8 нельзя молча переписывать: байты превратятся в U+FFFD.
bool readTextChecked(const QString &path, QString *text, bool *validUtf8)
{
    if (text) text->clear();
    if (validUtf8) *validUtf8 = true;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray bytes = f.readAll();
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString decoded = decoder.decode(bytes);
    if (text) *text = decoded;
    if (validUtf8) *validUtf8 = !decoder.hasError();
    return true;
}

// QSaveFile пишет во временный файл в том же каталоге и переименовывает его.
// Это атомарно и всё равно попадает под inotify Wayfire (IN_CREATE/IN_MOVED_TO в каталоге).
bool writeAtomic(const QString &path, const QString &content, QString *error)
{
    auto fail = [&](const QString &reason) {
        if (error) *error = reason;
        return false;
    };
    QFileInfo fi(path);
    if (!fi.dir().mkpath(QStringLiteral(".")))
        return fail(QStringLiteral("cannot create directory %1").arg(fi.dir().absolutePath()));

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("cannot open %1 for writing: %2").arg(path, f.errorString()));
    const QByteArray bytes = content.toUtf8();
    if (f.write(bytes) != bytes.size()) {
        f.cancelWriting();
        return fail(QStringLiteral("short write to %1: %2").arg(path, f.errorString()));
    }
    if (!f.commit())
        return fail(QStringLiteral("cannot commit %1: %2").arg(path, f.errorString()));
    return true;
}

// Старое имя используется в существующем коде; оставляем его как обёртку.
bool writeText(const QString &path, const QString &content)
{
    return writeAtomic(path, content);
}

bool parseBool(const QString &raw, bool fallback)
{
    const QString v = raw.trimmed().toLower();
    if (v == QLatin1String("true") || v == QLatin1String("yes") || v == QLatin1String("1"))
        return true;
    if (v == QLatin1String("false") || v == QLatin1String("no") || v == QLatin1String("0"))
        return false;
    return fallback;
}

// Разбирает заголовок вида "[section]" и "[section] # comment".
// Возвращает имя секции в нижнем регистре.
bool parseHeaderLine(const QString &line, QString *section)
{
    QString trimmed = line.trimmed();
    if (trimmed.startsWith(QChar(0xFEFF)))
        trimmed.remove(0, 1);
    if (!trimmed.startsWith(QLatin1Char('[')))
        return false;
    const int close = trimmed.indexOf(QLatin1Char(']'));
    if (close <= 1)
        return false;
    const QString rest = trimmed.mid(close + 1).trimmed();
    if (!rest.isEmpty() && !rest.startsWith(QLatin1Char('#')) && !rest.startsWith(QLatin1Char(';')))
        return false;
    if (section) *section = trimmed.mid(1, close - 1).trimmed().toLower();
    return true;
}

// Позиция начала комментария в строке INI с учётом кавычек и экранирования.
// Комментарием считаются # или ; в начале строки или после пробела.
int commentStart(const QString &line)
{
    bool escaped = false;
    bool inSingle = false;
    bool inDouble = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (escaped) {
            escaped = false;
            continue;
        }
        if (c == QLatin1Char('\\')) {
            escaped = true;
            continue;
        }
        if (c == QLatin1Char('\'') && !inDouble) {
            inSingle = !inSingle;
            continue;
        }
        if (c == QLatin1Char('"') && !inSingle) {
            inDouble = !inDouble;
            continue;
        }
        if (!inSingle && !inDouble && (c == QLatin1Char('#') || c == QLatin1Char(';'))
            && (i == 0 || line.at(i - 1).isSpace())) {
            return i;
        }
    }
    return -1;
}

// Сохраняет «хвост» заменяемой строки: пробелы и комментарий после значения.
QString lineSuffix(const QString &line)
{
    const int comment = commentStart(line);
    if (comment < 0) return {};
    int start = comment;
    while (start > 0 && (line.at(start - 1) == QLatin1Char(' ') || line.at(start - 1) == QLatin1Char('\t')))
        --start;
    return line.mid(start);
}

QString stripLineEnding(const QString &line)
{
    if (line.endsWith(QLatin1Char('\r'))) return line.chopped(1);
    return line;
}

// Последнее значение каждого ключа (Wayfire читает последнюю секцию/ключ).
// order получает ключи в порядке первого появления — так перенос
// пользовательских ключей остаётся предсказуемым.
QHash<QString, Value> parseValues(const QString &ini, QStringList *order)
{
    QHash<QString, Value> values;
    QString section;
    QString sectionOriginal;
    for (const QString &raw : ini.split(QLatin1Char('\n'))) {
        const QString line = stripLineEnding(raw).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))
            || line.startsWith(QLatin1Char(';')))
            continue;
        if (QString parsedSection; parseHeaderLine(line, &parsedSection)) {
            section = parsedSection;
            const int open = line.indexOf(QLatin1Char('['));
            const int close = open >= 0 ? line.indexOf(QLatin1Char(']'), open + 1) : -1;
            sectionOriginal = (open >= 0 && close > open)
                ? line.mid(open + 1, close - open - 1).trimmed()
                : line;
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0 || section.isEmpty()) continue;
        const QString key = line.left(eq).trimmed();
        if (key.isEmpty()) continue;
        QString value = line.mid(eq + 1);
        const int comment = commentStart(value);
        if (comment >= 0) value = value.left(comment);
        value = value.trimmed();

        const QString fullKey = section + QLatin1Char('\x1f') + key.toLower();
        if (order && !values.contains(fullKey)) order->append(fullKey);
        values.insert(fullKey, Value{ section, sectionOriginal, key, value });
    }
    return values;
}

bool hasSection(const QString &ini, const QString &name)
{
    for (const QString &raw : ini.split(QLatin1Char('\n'))) {
        QString section;
        if (parseHeaderLine(stripLineEnding(raw), &section) && section == name)
            return true;
    }
    return false;
}

QString updateSection(const QString &existingIni,
                      const QString &section,
                      const QList<QPair<QString, QString>> &updates)
{
    if (updates.isEmpty()) return existingIni;

    const bool hasCrLf = existingIni.contains(QLatin1String("\r\n"));
    QString text = hasCrLf ? QString(existingIni).replace(QLatin1String("\r\n"), QLatin1String("\n"))
                           : existingIni;
    const bool hadBom = text.startsWith(QChar(0xFEFF));
    if (hadBom) text.remove(0, 1);

    QStringList lines = text.isEmpty() ? QStringList{} : text.split('\n');
    if (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();

    const QString secLower = section.trimmed().toLower();
    int secStart = -1;
    int secEnd = lines.size();

    // Wayfire читает последнюю секцию с таким именем, поэтому правим последнюю,
    // а не первую: иначе изменение может быть затенено дубликатом.
    for (int i = 0; i < lines.size(); ++i) {
        QString curSec;
        if (!parseHeaderLine(stripLineEnding(lines.at(i)), &curSec)) continue;
        if (curSec == secLower) {
            secStart = i;
            secEnd = lines.size();
        } else if (secStart >= 0 && secEnd == lines.size()) {
            secEnd = i;
        }
    }

    if (secStart < 0) {
        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
            lines.append(QString());
        lines.append(QStringLiteral("[%1]").arg(section));
        for (const auto &kv : updates)
            lines.append(QStringLiteral("%1 = %2").arg(kv.first, kv.second));
        QString out = lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
        if (hasCrLf) out.replace(QLatin1String("\n"), QLatin1String("\r\n"));
        if (hadBom) out.prepend(QChar(0xFEFF));
        return out;
    }

    QSet<QString> handled;
    for (int i = secStart + 1; i < secEnd; ++i) {
        const QString raw = stripLineEnding(lines.at(i));
        const QString t = raw.trimmed();
        if (t.isEmpty() || t.startsWith('#') || t.startsWith(';')) continue;
        const int eq = t.indexOf('=');
        if (eq <= 0) continue;
        const QString keyLower = t.left(eq).trimmed().toLower();
        for (const auto &kv : updates) {
            if (kv.first.toLower() == keyLower) {
                lines[i] = QStringLiteral("%1 = %2").arg(kv.first, kv.second) + lineSuffix(raw);
                handled.insert(keyLower);
                break;
            }
        }
    }

    int insertPos = secEnd;
    while (insertPos > secStart + 1 && lines.at(insertPos - 1).trimmed().isEmpty())
        --insertPos;

    for (const auto &kv : updates) {
        if (!handled.contains(kv.first.toLower())) {
            lines.insert(insertPos, QStringLiteral("%1 = %2").arg(kv.first, kv.second));
            ++insertPos;
        }
    }

    QString out = lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
    if (hasCrLf) out.replace(QLatin1String("\n"), QLatin1String("\r\n"));
    if (hadBom) out.prepend(QChar(0xFEFF));
    return out;
}

} // namespace IniFile
