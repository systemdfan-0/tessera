#include "pixelart.h"

#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QSet>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    const QSize hd(1920, 1080);
    const QString outDir = qEnvironmentVariable("PIXELART_PREVIEW_DIR");
    if (!outDir.isEmpty())
        QDir().mkpath(outDir);
    for (const QString &scene : { QStringLiteral("mountains"), QStringLiteral("city"), QStringLiteral("forest") }) {
        QElapsedTimer t;
        t.start();
        QImage a = PixelArtProvider::render(scene, 1, hd);
        qint64 ms = t.elapsed();
        std::printf("%s: %lld ms\n", qPrintable(scene), static_cast<long long>(ms));
        CHECK(a.size() == hd);
        CHECK(ms < 300);
        CHECK(a == PixelArtProvider::render(scene, 1, hd));
        QImage b = PixelArtProvider::render(scene, 2, hd);
        CHECK(a != b);
        QSet<QRgb> colors;
        for (int y = 0; y < a.height(); y += 6)
            for (int x = 0; x < a.width(); x += 6)
                colors.insert(a.pixel(x, y));
        CHECK(colors.size() >= 6);
        QImage acc = PixelArtProvider::render(scene, 1, hd, QColor("#1BA1E2"));
        CHECK(acc != a);
        if (!outDir.isEmpty()) {
            a.save(outDir + "/" + scene + "-1.png");
            b.save(outDir + "/" + scene + "-2.png");
            acc.save(outDir + "/" + scene + "-1-accent.png");
        }
    }
    return 0;
}
