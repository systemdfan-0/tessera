#include "defaultapps.h"

#include "appmodel.h"

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace {
// Порядок категорий совпадает с тем, что показано на странице «Приложения по умолчанию».
const QList<QPair<QString, QString>> &categoryMimes()
{
    static const QList<QPair<QString, QString>> list = {
        { QStringLiteral("browser"), QStringLiteral("x-scheme-handler/http") },
        { QStringLiteral("filemanager"), QStringLiteral("inode/directory") },
        { QStringLiteral("mail"), QStringLiteral("x-scheme-handler/mailto") },
        { QStringLiteral("image"), QStringLiteral("image/png") },
        { QStringLiteral("video"), QStringLiteral("video/mp4") },
        { QStringLiteral("music"), QStringLiteral("audio/mpeg") },
        { QStringLiteral("text"), QStringLiteral("text/plain") },
    };
    return list;
}
} // namespace

DefaultApps::DefaultApps(QObject *parent) : QObject(parent) {}

QStringList DefaultApps::defaultCategories()
{
    QStringList out;
    for (const auto &p : categoryMimes()) out << p.first;
    return out;
}

QString DefaultApps::mimeForCategory(const QString &category)
{
    for (const auto &p : categoryMimes())
        if (p.first == category) return p.second;
    return {};
}

QString DefaultApps::normalizeDefault(const QString &xdgOutput)
{
    QString id = xdgOutput.trimmed();
    if (id.isEmpty() || id == QLatin1String("No default")) return {};
    if (id.endsWith(QLatin1String(".desktop"))) id.chop(8);
    return id;
}

QStringList DefaultApps::categories() const { return defaultCategories(); }

QString DefaultApps::mimeFor(const QString &category) const { return mimeForCategory(category); }

QString DefaultApps::queryDefault(const QString &mime) const
{
    const QString exe = QStandardPaths::findExecutable(QStringLiteral("xdg-mime"));
    if (exe.isEmpty() || mime.isEmpty()) return {};
    QProcess p;
    p.start(exe, { QStringLiteral("query"), QStringLiteral("default"), mime });
    if (!p.waitForFinished(3000)) return {};
    return normalizeDefault(QString::fromUtf8(p.readAllStandardOutput()));
}

QString DefaultApps::current(const QString &category) const
{
    const QString mime = mimeForCategory(category);
    if (mime.isEmpty()) return {};
    const auto it = m_cache.constFind(category);
    if (it != m_cache.constEnd()) return it.value();
    const QString id = queryDefault(mime);
    m_cache.insert(category, id);
    return id;
}

QVariantList DefaultApps::handlers(const QString &category) const
{
    const QString mime = mimeForCategory(category);
    if (mime.isEmpty()) return {};
    return AppModel::instance()->appsByMimeType(mime);
}

bool DefaultApps::set(const QString &category, const QString &appId)
{
    const QString mime = mimeForCategory(category);
    if (mime.isEmpty()) return false;
    const AppEntry *entry = AppModel::instance()->entry(appId);
    if (!entry) return false;
    const QString file = QFileInfo(entry->file).fileName();
    if (file.isEmpty()) return false;

    const QString exe = QStandardPaths::findExecutable(QStringLiteral("xdg-mime"));
    if (exe.isEmpty()) return false;
    QProcess p;
    p.start(exe, { QStringLiteral("default"), file, mime });
    if (!p.waitForFinished(3000)) return false;
    const bool ok = p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    if (ok) m_cache.insert(category, appId);
    emit changed();
    return ok;
}

void DefaultApps::refresh()
{
    m_cache.clear();
    emit changed();
}
