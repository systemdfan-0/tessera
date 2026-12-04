#pragma once

#include <QColor>
#include <QImage>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>

// Procedural pixel-art wallpapers. Image id: "<scene>/<seed>[?accent=%23RRGGBB]",
// scenes: mountains, city, forest. Output is deterministic for (scene, seed, size, accent).
class PixelArtProvider : public QQuickImageProvider
{
public:
    PixelArtProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    // Renders at low resolution (short side ~180 px) and upscales with nearest-neighbour to `out`.
    // An invalid `accent` means default palette. Unknown scene falls back to mountains.
    static QImage render(const QString &scene, quint32 seed, QSize out, QColor accent = {});
};
