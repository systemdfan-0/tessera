#include "appmodel.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>
#include <algorithm>

AppModel::AppModel(QObject *parent) : QAbstractListModel(parent)
{
    // Ключи локализации по убыванию точности: Name[ru_RU], Name[ru]
    const QString loc = QLocale::system().name(); // ru_RU
    m_langKeys << loc << loc.section('_', 0, 0);
    m_desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':', Qt::SkipEmptyParts);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(600);
    connect(&m_debounce, &QTimer::timeout, this, &AppModel::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    reload();
}

QStringList AppModel::applicationDirs()
{
    QStringList dirs;
    dirs << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/applications";
    QString xdg = qEnvironmentVariable("XDG_DATA_DIRS");
    if (xdg.isEmpty()) xdg = "/usr/local/share:/usr/share";
    for (const QString &d : xdg.split(':', Qt::SkipEmptyParts)) dirs << QDir::cleanPath(d) + "/applications";
    const QStringList extra = { QDir::homePath() + "/.local/share/flatpak/exports/share/applications",
                                "/var/lib/flatpak/exports/share/applications" };
    for (const QString &e : extra) if (!dirs.contains(e)) dirs << e;
    dirs.removeDuplicates();
    return dirs;
}

static bool truthy(const QString &v) { return v.trimmed().compare("true", Qt::CaseInsensitive) == 0; }

static QStringList listValue(const QString &v)
{
    QStringList out;
    for (const QString &p : v.split(';', Qt::SkipEmptyParts)) out << p.trimmed();
    return out;
}

bool AppModel::parse(const QString &file, const QString &id, AppEntry &out) const
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    bool inMain = false;
    QHash<QString, QString> kv;
    while (!ts.atEnd()) {
        const QString line = ts.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        if (line.startsWith('[')) { inMain = (line == "[Desktop Entry]"); continue; }
        if (!inMain) continue;
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        kv.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
    if (kv.value("Type") != "Application") return false;
    if (truthy(kv.value("NoDisplay")) || truthy(kv.value("Hidden"))) return false;
    if (kv.value("Exec").isEmpty()) return false;

    const QStringList only = listValue(kv.value("OnlyShowIn"));
    const QStringList notIn = listValue(kv.value("NotShowIn"));
    auto intersects = [this](const QStringList &l) {
        for (const QString &d : m_desktops) if (l.contains(d, Qt::CaseInsensitive)) return true;
        return false;
    };
    if (!only.isEmpty() && !intersects(only)) return false;
    if (!notIn.isEmpty() && intersects(notIn)) return false;

    // TryExec: если программы нет — не показываем
    const QString tryExec = kv.value("TryExec");
    if (!tryExec.isEmpty()) {
        if (QDir::isAbsolutePath(tryExec) ? !QFile::exists(tryExec) : QStandardPaths::findExecutable(tryExec).isEmpty())
            return false;
    }

    auto loc = [&](const QString &key) {
        for (const QString &l : m_langKeys) {
            const QString v = kv.value(key + '[' + l + ']');
            if (!v.isEmpty()) return v;
        }
        return kv.value(key);
    };
    out.id = id;
    out.file = file;
    out.name = loc("Name");
    out.genericName = loc("GenericName");
    out.comment = loc("Comment");
    out.icon = kv.value("Icon");
    out.exec = kv.value("Exec");
    out.path = kv.value("Path");
    out.keywords = listValue(loc("Keywords"));
    out.categories = listValue(kv.value("Categories"));
    out.mimeTypes = listValue(kv.value("MimeType"));
    out.terminal = truthy(kv.value("Terminal"));
    return !out.name.isEmpty();
}

void AppModel::reload()
{
    QList<AppEntry> apps;
    QSet<QString> seen;
    const QStringList dirs = applicationDirs();
    for (const QString &dir : dirs) {
        if (!QDir(dir).exists()) continue;
        QDirIterator it(dir, { "*.desktop" }, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString file = it.next();
            // id по спецификации: путь от папки applications, '/' → '-'
            QString id = QDir(dir).relativeFilePath(file);
            id.chop(8);
            id.replace('/', '-');
            if (seen.contains(id)) continue; // первая найденная папка важнее
            seen.insert(id);
            AppEntry e;
            if (parse(file, id, e)) apps << e;
        }
    }

    QCollator coll(QLocale::system());
    coll.setCaseSensitivity(Qt::CaseInsensitive);
    coll.setNumericMode(true);
    std::sort(apps.begin(), apps.end(), [&](const AppEntry &a, const AppEntry &b) { return coll.compare(a.name, b.name) < 0; });

    beginResetModel();
    m_apps = apps;
    m_index.clear();
    for (int i = 0; i < m_apps.size(); ++i) m_index.insert(m_apps[i].id, i);
    endResetModel();

    const QStringList watched = m_watcher.directories();
    if (!watched.isEmpty()) m_watcher.removePaths(watched);
    for (const QString &d : dirs) if (QDir(d).exists()) m_watcher.addPath(d);

    emit countChanged();
    emit reloaded();
}

int AppModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_apps.size(); }

static QString letterOf(const QString &name)
{
    if (name.isEmpty()) return "#";
    const QChar c = name.at(0).toUpper();
    return c.isLetter() ? QString(c) : QStringLiteral("#");
}

QVariant AppModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_apps.size()) return {};
    const AppEntry &a = m_apps.at(index.row());
    switch (role) {
    case IdRole: return a.id;
    case Qt::DisplayRole:
    case NameRole: return a.name;
    case IconRole: return a.icon;
    case CommentRole: return a.comment.isEmpty() ? a.genericName : a.comment;
    case LetterRole: return letterOf(a.name);
    case TerminalRole: return a.terminal;
    }
    return {};
}

QHash<int, QByteArray> AppModel::roleNames() const
{
    return { { IdRole, "appId" }, { NameRole, "name" }, { IconRole, "iconName" }, { CommentRole, "comment" },
             { LetterRole, "letter" }, { TerminalRole, "terminal" } };
}

const AppEntry *AppModel::entry(const QString &id) const
{
    const auto it = m_index.constFind(id);
    return it == m_index.cend() ? nullptr : &m_apps.at(*it);
}

bool AppModel::has(const QString &id) const { return m_index.contains(id); }

QVariantMap AppModel::get(const QString &id) const
{
    const AppEntry *a = entry(id);
    if (!a) return {};
    return { { "appId", a->id }, { "name", a->name }, { "iconName", a->icon },
             { "comment", a->comment.isEmpty() ? a->genericName : a->comment }, { "letter", letterOf(a->name) } };
}

QString AppModel::firstOf(const QStringList &ids) const
{
    for (const QString &id : ids) if (has(id)) return id;
    return {};
}

QStringList AppModel::search(const QString &query) const
{
    const QString q = query.trimmed();
    if (q.isEmpty()) return {};
    // Сначала совпадения с начала названия, потом с начала слова, потом по описанию и ключевым словам
    QList<QPair<int, QString>> scored;
    for (const AppEntry &a : m_apps) {
        int score = -1;
        if (a.name.startsWith(q, Qt::CaseInsensitive)) score = 0;
        else if (a.name.contains(' ' + q, Qt::CaseInsensitive)) score = 1;
        else if (a.name.contains(q, Qt::CaseInsensitive)) score = 2;
        else if (a.genericName.contains(q, Qt::CaseInsensitive) || a.id.contains(q, Qt::CaseInsensitive)) score = 3;
        else {
            for (const QString &k : a.keywords) if (k.startsWith(q, Qt::CaseInsensitive)) { score = 4; break; }
            if (score < 0 && a.comment.contains(q, Qt::CaseInsensitive)) score = 5;
        }
        if (score >= 0) scored << qMakePair(score, a.id);
    }
    std::stable_sort(scored.begin(), scored.end(), [](auto &x, auto &y) { return x.first < y.first; });
    QStringList out;
    for (auto &p : scored) out << p.second;
    return out;
}

QStringList AppModel::byCategory(const QString &category, int max) const
{
    QStringList out;
    for (const AppEntry &a : m_apps) {
        if (a.categories.contains(category, Qt::CaseInsensitive)) out << a.id;
        if (out.size() >= max) break;
    }
    return out;
}

QVariantList AppModel::all() const
{
    QVariantList out;
    out.reserve(m_apps.size());
    for (const AppEntry &a : m_apps)
        out << QVariantMap { { "appId", a.id }, { "name", a.name }, { "iconName", a.icon }, { "letter", letterOf(a.name) } };
    return out;
}

QVariantList AppModel::appsByMimeType(const QString &mime) const
{
    QVariantList out;
    if (mime.isEmpty()) return out;
    for (const AppEntry &a : m_apps) {
        if (!a.mimeTypes.contains(mime)) continue;
        out << QVariantMap { { "appId", a.id }, { "name", a.name }, { "iconName", a.icon }, { "letter", letterOf(a.name) } };
    }
    return out;
}

QString AppModel::idForDesktopFile(const QString &basename) const
{
    if (basename.isEmpty()) return {};
    for (const AppEntry &a : m_apps)
        if (QFileInfo(a.file).fileName() == basename) return a.id;
    return {};
}
