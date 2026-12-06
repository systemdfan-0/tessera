// SysInfo::existingFiles: выбранные фото, которых уже нет на диске, отбрасываются.
#include "sysinfo.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QUrl>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static bool writeFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write("x") == 1;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString plain = dir.filePath("one.png");
    const QString spaced = dir.filePath("two with space.jpg");
    CHECK(writeFile(plain));
    CHECK(writeFile(spaced));

    const QString plainUrl = QUrl::fromLocalFile(plain).toString();
    const QString spacedUrl = QUrl::fromLocalFile(spaced).toString();
    const QString missingUrl = QUrl::fromLocalFile(dir.filePath("gone.png")).toString();
    const QString dirUrl = QUrl::fromLocalFile(dir.path()).toString();

    SysInfo sys;
    // Порядок сохраняется, пустые строки и пропавшие файлы выпадают,
    // локальный путь без file:// тоже принимается.
    const QStringList filtered = sys.existingFiles({ plainUrl, missingUrl, spacedUrl, QString(), plain });
    CHECK(filtered.size() == 3);
    CHECK(filtered.value(0) == plainUrl);
    CHECK(filtered.value(1) == spacedUrl);
    CHECK(filtered.value(2) == plain);

    // Каталог — не файл, пустой список — пустой результат.
    CHECK(sys.existingFiles({ dirUrl }).isEmpty());
    CHECK(sys.existingFiles({}).isEmpty());
    CHECK(sys.existingFiles({ QString() }).isEmpty());

    // URL с пробелом действительно указывает на созданный файл.
    CHECK(QUrl(spacedUrl).toLocalFile() == spaced);

    std::puts("sysinfo: ok");
    return 0;
}
