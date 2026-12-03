#include "livedata.h"
#include "appmodel.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

// ---------- VDF (формат конфигов Steam): "ключ" "значение" и "ключ" { ... } ----------
namespace {
struct Vdf {
    const QString &s;
    int i = 0;
    explicit Vdf(const QString &src) : s(src) {}
    void ws()
    {
        while (i < s.size()) {
            if (s[i].isSpace()) { ++i; continue; }
            if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') ++i; continue; }
            break;
        }
    }
    bool str(QString &out)
    {
        ws();
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        out.clear();
        while (i < s.size() && s[i] != '"') {
            if (s[i] == '\\' && i + 1 < s.size()) { ++i; out += s[i] == 'n' ? QChar('\n') : s[i]; }
            else out += s[i];
            ++i;
        }
        ++i;
        return true;
    }
    QVariantMap obj(int depth = 0)
    {
        QVariantMap m;
        while (true) {
            ws();
            if (i >= s.size()) break;
            if (s[i] == '}') { ++i; break; }
            QString key;
            if (!str(key)) { ++i; continue; }
            ws();
            if (i < s.size() && s[i] == '{') { ++i; m.insert(key.toLower(), depth < 12 ? obj(depth + 1) : QVariantMap()); }
            else { QString v; str(v); m.insert(key.toLower(), v); }
        }
        return m;
    }
};
QVariantMap readVdf(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QString src = QString::fromUtf8(f.readAll());
    Vdf p(src);
    return p.obj();
}
QVariantMap at(const QVariantMap &m, const QStringList &keys)
{
    QVariantMap cur = m;
    for (const QString &k : keys) cur = cur.value(k.toLower()).toMap();
    return cur;
}
QString firstFile(const QString &dir, const QStringList &names)
{
    for (const QString &n : names) if (QFile::exists(dir + "/" + n)) return dir + "/" + n;
    QDirIterator it(dir, names, QDir::Files, QDirIterator::Subdirectories); // новая раскладка кэша: подпапки с хешем
    return it.hasNext() ? it.next() : QString();
}
QString toUrl(const QString &p) { return p.isEmpty() ? QString() : QUrl::fromLocalFile(p).toString(); }
}

// ---------- недавние файлы ----------
void LiveData::loadRecent()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/recently-used.xbel";
    const QFileInfo fi(path);
    if (!fi.exists() || fi.lastModified() == m_recentStamp) return;
    m_recentStamp = fi.lastModified();
    m_recent.clear();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return;
    QXmlStreamReader x(&f);
    QString href;
    QDateTime modified;
    while (!x.atEnd()) {
        x.readNext();
        if (!x.isStartElement()) continue;
        if (x.name() == QLatin1String("bookmark")) {
            href = x.attributes().value("href").toString();
            modified = QDateTime::fromString(x.attributes().value("modified").toString(), Qt::ISODateWithMs);
        } else if (x.name() == QLatin1String("application") && !href.isEmpty()) {
            const QUrl url(href);
            if (!url.isLocalFile()) continue;
            const QString file = url.toLocalFile();
            const QString exec = x.attributes().value("exec").toString().remove('\'');
            const QDateTime when = QDateTime::fromString(x.attributes().value("modified").toString(), Qt::ISODateWithMs);
            const QDateTime t = when.isValid() ? when : modified;
            QStringList keys = { x.attributes().value("name").toString().toLower() };
            const QString bin = QFileInfo(QProcess::splitCommand(exec).value(0)).fileName().toLower();
            if (!bin.isEmpty() && bin != "gio" && bin != "xdg-open") keys << bin;
            for (const QString &k : keys) {
                if (k.isEmpty()) continue;
                const QVariantMap old = m_recent.value(k);
                if (!old.isEmpty() && old.value("when").toDateTime() >= t) continue;
                m_recent.insert(k, { { "path", file }, { "when", t } });
            }
        }
    }
}

QVariantMap LiveData::recentFor(const QString &appId)
{
    loadRecent();
    const AppEntry *a = AppModel::instance()->entry(appId);
    if (!a) return {};
    QStringList keys;
    const QStringList argv = QProcess::splitCommand(a->exec);
    if (!argv.isEmpty() && argv.first() != "env" && argv.first() != "flatpak") keys << QFileInfo(argv.first()).fileName().toLower();
    keys << appId.toLower() << appId.section('.', -1).toLower() << a->name.toLower();
    for (const QString &k : keys) {
        const QVariantMap r = m_recent.value(k);
        if (r.isEmpty()) continue;
        const QString file = r.value("path").toString();
        if (!QFileInfo::exists(file)) continue;
        const QString mime = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension).name();
        return { { "name", QFileInfo(file).fileName() }, { "url", toUrl(file) }, { "image", mime.startsWith("image/") && !mime.contains("svg") },
                 { "folder", QFileInfo(file).dir().dirName() } };
    }
    return {};
}

// ---------- Steam ----------
QString LiveData::steamRoot() const
{
    for (const QString &p : { QDir::homePath() + "/.local/share/Steam", QDir::homePath() + "/.steam/steam",
                              QDir::homePath() + "/.var/app/com.valvesoftware.Steam/.local/share/Steam" })
        if (QFileInfo(p + "/appcache").isDir()) return QFileInfo(p).canonicalFilePath();
    return {};
}

QVariantMap LiveData::gameInfo(const QString &gameId)
{
    if (m_games.contains(gameId)) return m_games.value(gameId);
    const QString root = steamRoot();
    if (root.isEmpty()) return {};
    QVariantMap g { { "gameId", gameId } };
    const QString art = root + "/appcache/librarycache/" + gameId;
    g.insert("cover", toUrl(firstFile(art, { "library_600x900.jpg", "library_600x900_2x.jpg" })));
    g.insert("header", toUrl(firstFile(art, { "header.jpg", "library_header.jpg" })));
    g.insert("hero", toUrl(firstFile(art, { "library_hero.jpg" })));
    // название из appmanifest во всех библиотеках
    QStringList libs = { root };
    const QVariantMap lf = readVdf(root + "/steamapps/libraryfolders.vdf").value("libraryfolders").toMap();
    for (const QVariant &v : lf) { const QString p = v.toMap().value("path").toString(); if (!p.isEmpty()) libs << p; }
    libs.removeDuplicates();
    for (const QString &lib : libs) {
        const QVariantMap st = readVdf(lib + "/steamapps/appmanifest_" + gameId + ".acf").value("appstate").toMap();
        if (!st.value("name").toString().isEmpty()) { g.insert("name", st.value("name")); break; }
    }
    m_games.insert(gameId, g);
    return g;
}

QVariantMap LiveData::steamGame(const QString &appId)
{
    const AppEntry *a = AppModel::instance()->entry(appId);
    if (!a) return {};
    static const QRegularExpression re("steam://rungameid/(\\d+)");
    const auto m = re.match(a->exec);
    if (!m.hasMatch()) return {};
    QVariantMap g = gameInfo(m.captured(1));
    if (!g.isEmpty() && g.value("name").toString().isEmpty()) g.insert("name", a->name);
    return g;
}

QVariantMap LiveData::steamLast()
{
    if (m_lastChecked.isValid() && m_lastChecked.secsTo(QDateTime::currentDateTime()) < 60) return m_last;
    m_lastChecked = QDateTime::currentDateTime();
    const QString root = steamRoot();
    if (root.isEmpty()) return m_last = {};
    QString bestId;
    qint64 bestT = 0;
    QDirIterator users(root + "/userdata", QDir::Dirs | QDir::NoDotAndDotDot);
    while (users.hasNext()) {
        const QString cfg = users.next() + "/config/localconfig.vdf";
        if (!QFile::exists(cfg)) continue;
        const QVariantMap apps = at(readVdf(cfg), { "UserLocalConfigStore", "Software", "Valve", "Steam", "apps" });
        for (auto it = apps.cbegin(); it != apps.cend(); ++it) {
            const qint64 t = it.value().toMap().value("lastplayed").toLongLong();
            if (t > bestT) { bestT = t; bestId = it.key(); }
        }
    }
    if (bestId.isEmpty()) return m_last = {};
    m_last = gameInfo(bestId);
    m_last.insert("when", QDateTime::fromSecsSinceEpoch(bestT));
    return m_last;
}
