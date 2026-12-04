#include "pixelart.h"

#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

struct Rng {
    quint32 s;
    explicit Rng(quint32 seed)
    {
        // scramble so small seeds give unrelated streams
        quint32 z = seed + 0x9E3779B9u;
        z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
        z = (z ^ (z >> 13)) * 0xC2B2AE35u;
        z ^= z >> 16;
        s = z ? z : 0x1234567u;
    }
    quint32 next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    double f() { return (next() >> 8) / 16777216.0; }
    double range(double a, double b) { return a + (b - a) * f(); }
    int irange(int a, int b) { return a + int(next() % quint32(b - a + 1)); } // inclusive
};

struct Col {
    double r, g, b;
};

Col lerp(Col a, Col b, double t)
{
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t };
}

Col hex(unsigned v)
{
    return { double((v >> 16) & 255), double((v >> 8) & 255), double(v & 255) };
}

QRgb pack(Col c)
{
    auto cl = [](double v) { return std::clamp(int(std::lround(v)), 0, 255); };
    return qRgb(cl(c.r), cl(c.g), cl(c.b));
}

// Pull a colour's hue toward the accent while keeping its lightness.
Col tint(Col c, const QColor &accent, double amount)
{
    if (!accent.isValid())
        return c;
    QColor q = QColor::fromRgb(std::clamp(int(c.r), 0, 255), std::clamp(int(c.g), 0, 255), std::clamp(int(c.b), 0, 255));
    float h, s, l, a;
    q.getHslF(&h, &s, &l, &a);
    float ah, as, al, aa;
    accent.getHslF(&ah, &as, &al, &aa);
    if (ah < 0)
        return c;
    if (h < 0)
        h = ah;
    double d = ah - h;
    if (d > 0.5) d -= 1;
    if (d < -0.5) d += 1;
    double nh = h + d * amount;
    if (nh < 0) nh += 1;
    if (nh >= 1) nh -= 1;
    double ns = std::clamp(s * (1 - amount) + std::max<double>(as * 0.8, s) * amount, 0.0, 1.0);
    QColor r = QColor::fromHslF(nh, ns, l);
    return { double(r.red()), double(r.green()), double(r.blue()) };
}

const int kBayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
double bayer(int x, int y) { return (kBayer[(y & 3) * 4 + (x & 3)] + 0.5) / 16.0; }

// Quantise v in [0,1] into n bands; only a narrow zone around each band edge is dithered.
int band(double v, int n, int x, int y)
{
    v = std::clamp(v, 0.0, 0.9999) * (n - 1);
    int i = int(v);
    double fr = v - i;
    double t = std::clamp((fr - 0.5) * 2.5 + 0.5, 0.0, 1.0);
    return std::min(n - 1, i + (t > bayer(x, y) ? 1 : 0));
}

struct Canvas {
    int w, h;
    QImage img;
    Canvas(int w_, int h_) : w(w_), h(h_), img(w_, h_, QImage::Format_RGB32) { img.fill(Qt::black); }
    void set(int x, int y, Col c)
    {
        if (x >= 0 && y >= 0 && x < w && y < h)
            reinterpret_cast<QRgb *>(img.scanLine(y))[x] = pack(c);
    }
    void rect(int x0, int y0, int x1, int y1, Col c)
    {
        for (int y = std::max(0, y0); y <= std::min(h - 1, y1); ++y)
            for (int x = std::max(0, x0); x <= std::min(w - 1, x1); ++x)
                set(x, y, c);
    }
    void disc(double cx, double cy, double r, Col c)
    {
        for (int y = int(cy - r) - 1; y <= int(cy + r) + 1; ++y)
            for (int x = int(cx - r) - 1; x <= int(cx + r) + 1; ++x)
                if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r)
                    set(x, y, c);
    }
    Col get(int x, int y) const
    {
        QRgb p = reinterpret_cast<const QRgb *>(img.constScanLine(y))[x];
        return { double(qRed(p)), double(qGreen(p)), double(qBlue(p)) };
    }
};

struct Noise1D {
    std::vector<double> t;
    explicit Noise1D(Rng &r, int n = 256) : t(n)
    {
        for (auto &v : t) v = r.f();
    }
    double at(double x) const
    {
        int n = int(t.size());
        double fl = std::floor(x);
        int i = ((int(fl) % n) + n) % n;
        double u = x - fl;
        u = u * u * (3 - 2 * u);
        return t[i] * (1 - u) + t[(i + 1) % n] * u;
    }
    double fbm(double x, int oct = 4) const
    {
        double sum = 0, amp = 0.5, norm = 0;
        for (int o = 0; o < oct; ++o) {
            sum += at(x) * amp;
            norm += amp;
            x *= 2.03;
            amp *= 0.5;
        }
        return sum / norm;
    }
};

std::vector<Col> ramp(const std::vector<Col> &stops, int n)
{
    std::vector<Col> out(n);
    for (int i = 0; i < n; ++i) {
        double p = double(i) / (n - 1) * double(stops.size() - 1);
        int k = std::min(int(p), int(stops.size()) - 2);
        out[i] = lerp(stops[k], stops[k + 1], p - k);
    }
    return out;
}

void fillSky(Canvas &c, const std::vector<Col> &bands, int horizon)
{
    int n = int(bands.size());
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x)
            c.set(x, y, bands[band(double(y) / std::max(1, horizon), n, x, y)]);
}

void stars(Canvas &c, Rng &r, int count, int maxY, Col col, Col dim)
{
    for (int i = 0; i < count; ++i) {
        int x = r.irange(0, c.w - 1);
        int y = int(std::pow(r.f(), 1.4) * maxY);
        bool bright = r.f() < 0.2;
        c.set(x, y, bright ? col : dim);
        if (bright && r.f() < 0.35) {
            c.set(x - 1, y, dim);
            c.set(x + 1, y, dim);
            c.set(x, y - 1, dim);
            c.set(x, y + 1, dim);
        }
    }
}

void moon(Canvas &c, double cx, double cy, double r, Col body, Col shade, Col halo, bool craters, Rng &rng)
{
    double hr = r * 2.6;
    for (int y = int(cy - hr); y <= int(cy + hr); ++y)
        for (int x = int(cx - hr); x <= int(cx + hr); ++x) {
            if (x < 0 || y < 0 || x >= c.w || y >= c.h) continue;
            double d = std::hypot(x - cx, y - cy);
            if (d > r && d < hr) {
                double v = 1 - (d - r) / (hr - r);
                if (v > 0.45 && v * v * 0.5 > bayer(x, y) * 0.5 + 0.04)
                    c.set(x, y, lerp(c.get(x, y), halo, 0.35));
            }
        }
    c.disc(cx, cy, r, body);
    if (craters) {
        for (int i = 0; i < 4; ++i) {
            double a = rng.range(0, 6.283), d = rng.range(0, r * 0.6);
            double px = cx + std::cos(a) * d, py = cy + std::sin(a) * d;
            for (int y = int(py - 1); y <= int(py + 1); ++y)
                for (int x = int(px - 1); x <= int(px + 1); ++x)
                    if (std::hypot(x - cx, y - cy) < r - 1 && std::hypot(x - px, y - py) <= 1.2)
                        c.set(x, y, shade);
        }
    }
}

// ---------------------------------------------------------------- mountains
void drawMountains(Canvas &c, Rng &r, const QColor &accent)
{
    const int W = c.w, H = c.h;
    int horizon = int(H * 0.72);
    Col top = tint(hex(0x14153A), accent, 0.55), mid = tint(hex(0x5A3F7A), accent, 0.4);
    Col low = tint(hex(0xE58A6E), accent, 0.3), glow = tint(hex(0xFFD08A), accent, 0.2);
    auto sky = ramp({ top, mid, low, glow }, 12);
    fillSky(c, sky, horizon);
    stars(c, r, 70, int(H * 0.38), hex(0xFFF4DC), tint(hex(0x8A86B8), accent, 0.4));

    bool sun = r.f() < 0.5;
    double sx = r.range(W * 0.18, W * 0.82), sy = r.range(H * 0.2, H * 0.36);
    if (sun)
        moon(c, sx, sy, H * 0.06, hex(0xFFE9B0), hex(0xFFE9B0), glow, false, r);
    else
        moon(c, sx, sy, H * 0.045, hex(0xF4F0E4), hex(0xCFC9D8), hex(0xBFB8E8), true, r);

    const int layers = 5;
    Col fog = sky[8];
    Col snow = hex(0xF4F1FF), snowShade = tint(hex(0xB8B2E0), accent, 0.4);
    Col farRock = tint(hex(0x8C6A9C), accent, 0.35), nearRock = tint(hex(0x1B1A33), accent, 0.35);
    for (int L = 0; L < layers; ++L) {
        double depth = double(L) / (layers - 1); // 0 far .. 1 near
        Col rock = lerp(farRock, nearRock, std::pow(depth, 0.9));
        Noise1D nz(r);
        double base = H * (0.50 + 0.34 * depth);
        double amp = H * (0.26 - 0.08 * depth);
        double freq = 0.011 + 0.010 * depth;
        double off = r.range(0, 100);
        bool snowy = L < 3;
        for (int x = 0; x < W; ++x) {
            double n = nz.fbm(off + x * freq, 4);
            double ridged = 1 - std::abs(n * 2 - 1);
            double ridge = base - amp * (0.35 * n + 0.65 * ridged * ridged);
            int top = int(ridge);
            int snowDepth = 2 + int(nz.at(x * 0.3 + off) * 9);
            double snowLine = base - amp * 0.30;
            for (int y = top; y < H; ++y) {
                double dd = (y - ridge) / (H * 0.30);
                double f = std::clamp(0.55 * (1 - depth) - dd * 0.9, 0.0, 1.0);
                int step = band(f, 4, x, y);
                Col col = lerp(rock, fog, step / 3.0 * 0.85);
                if (snowy && y < snowLine && y - top < snowDepth) {
                    bool shade = ((x + y) & 1) && (y - top > 1);
                    col = lerp(shade ? snowShade : snow, fog, 0.55 * (1 - depth) + 0.1);
                }
                c.set(x, y, col);
            }
        }
        if (L == 2) { // mist band
            for (int y = int(H * 0.62); y < int(H * 0.72); ++y)
                for (int x = 0; x < W; ++x) {
                    double v = (y - H * 0.62) / (H * 0.10);
                    if (v * 0.5 > bayer(x, y) * 0.5)
                        c.set(x, y, lerp(c.get(x, y), fog, 0.4));
                }
        }
    }
    // foreground pines on the edges
    Col pine = tint(hex(0x0E0D1E), accent, 0.2);
    for (int i = 0; i < 12; ++i) {
        double cx = r.f() < 0.5 ? r.range(-6, W * 0.22) : r.range(W * 0.78, W + 6);
        int th = r.irange(int(H * 0.12), int(H * 0.26));
        int by = H + 2;
        for (int y = 0; y < th; ++y) {
            double t = double(y) / th;
            double tier = t * 5;
            double hw = (0.8 + (tier - std::floor(tier)) * 2.2) * (0.5 + t * 1.2);
            c.rect(int(cx - hw), by - th + y, int(cx + hw), by - th + y, pine);
        }
    }
}

// ---------------------------------------------------------------- city
void drawCity(Canvas &c, Rng &r, const QColor &accent)
{
    const int W = c.w, H = c.h;
    int horizon = int(H * 0.80);
    Col top = tint(hex(0x0B0B25), accent, 0.5), mid = tint(hex(0x2A2260), accent, 0.45);
    Col low = tint(hex(0x8E3F7A), accent, 0.3), glow = tint(hex(0xF0804F), accent, 0.15);
    auto sky = ramp({ top, mid, low, glow }, 11);
    fillSky(c, sky, horizon);
    stars(c, r, 90, int(H * 0.45), hex(0xFFFFFF), tint(hex(0x6A66A8), accent, 0.4));
    moon(c, r.range(W * 0.15, W * 0.85), r.range(H * 0.12, H * 0.3), H * 0.05, hex(0xFBF6E6), hex(0xD3CCDF), hex(0xB6A9F0), true, r);

    struct Layer { Col wall; Col win; double hMin, hMax; int wMin, wMax; double lit; };
    Col far = lerp(sky[8], hex(0x3B2A63), 0.6), mid2 = hex(0x251D4A), near = tint(hex(0x120F2A), accent, 0.2);
    std::vector<Layer> layers = {
        { far, lerp(far, hex(0xFFC77A), 0.25), 0.28, 0.50, 8, 18, 0.10 },
        { mid2, hex(0xE8A24C), 0.22, 0.50, 10, 22, 0.35 },
        { near, hex(0xFFD36B), 0.18, 0.46, 12, 28, 0.35 },
    };
    Col coolWin = hex(0x7FD6F5);
    for (size_t L = 0; L < layers.size(); ++L) {
        const Layer &ly = layers[L];
        int x = -r.irange(0, 8);
        int groundY = horizon + (L == 2 ? int(H * 0.04) : 0);
        while (x < W) {
            int bw = r.irange(ly.wMin, ly.wMax);
            int bh = int(H * r.range(ly.hMin, ly.hMax));
            if (r.f() < 0.15) bh = int(bh * 1.4);
            int top = groundY - bh;
            c.rect(x, top, x + bw - 1, H - 1, ly.wall);
            if (L > 0) {
                c.rect(x, top, x, H - 1, lerp(ly.wall, hex(0x6A5AA8), 0.25));
                if (r.f() < 0.4) {
                    int sw = bw / 2, sh = r.irange(3, 8);
                    c.rect(x + bw / 4, top - sh, x + bw / 4 + sw - 1, top, ly.wall);
                }
                if (r.f() < 0.25) {
                    int ax = x + bw / 2, ah = r.irange(5, 12);
                    c.rect(ax, top - ah, ax, top, ly.wall);
                    if (L == 2) c.set(ax, top - ah - 1, hex(0xFF4A5A));
                }
            }
            int pitch = L == 0 ? 3 : 4;
            for (int wy = top + 3; wy < groundY - 2; wy += pitch)
                for (int wx = x + 2; wx < x + bw - 2; wx += pitch) {
                    if (r.f() < ly.lit) {
                        Col wc = (L > 0 && r.f() < 0.12) ? coolWin : ly.win;
                        c.set(wx, wy, wc);
                        if (L > 0) c.set(wx + 1, wy, wc);
                    }
                }
            x += bw + (L == 2 ? r.irange(0, 3) : 0);
        }
    }
    int sy = horizon + int(H * 0.04);
    Col street = hex(0x0A0818), lamp = hex(0xFFB35A);
    c.rect(0, sy + 4, W - 1, H - 1, street);
    for (int y = sy + 4; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (y - sy < 8 && bayer(x, y) > (y - sy - 4) / 4.0)
                c.set(x, y, lerp(street, lamp, 0.12));
    for (int x = 6; x < W; x += 38) {
        c.rect(x, sy - 8, x, sy + 4, hex(0x050410));
        c.set(x, sy - 9, lamp);
        c.set(x + 1, sy - 9, lamp);
        c.set(x - 1, sy - 8, lerp(hex(0x251D4A), lamp, 0.4));
    }
}

// ---------------------------------------------------------------- forest
void pine(Canvas &c, double cx, int baseY, int h, double w, Col dark, Col lite, Col snow, Col snowShade)
{
    int tiers = std::max(3, h / 7);
    int top = baseY - h;
    for (int y = 0; y < h; ++y) {
        double t = double(y) / h;
        double tp = t * tiers;
        int tier = int(tp);
        double loc = tp - tier;
        double hw = (0.18 + 0.82 * loc) * (0.30 + 0.70 * double(tier + 1) / tiers) * w * 0.5 + 0.4;
        for (int x = int(std::floor(cx - hw)); x <= int(std::floor(cx + hw)); ++x) {
            double u = (x - cx) / std::max(hw, 0.5);
            Col col = u < -0.1 ? lite : dark;
            if (loc < 0.45 && std::abs(u) < 0.92 - loc * 0.5)
                col = u < 0 ? snow : snowShade;
            c.set(x, top + y, col);
        }
    }
    c.rect(int(cx), baseY, int(cx), baseY + 2, dark);
}

void drawForest(Canvas &c, Rng &r, const QColor &accent)
{
    const int W = c.w, H = c.h;
    int horizon = int(H * 0.62);
    Col top = tint(hex(0x0F1A3C), accent, 0.5), mid = tint(hex(0x2C4C86), accent, 0.45);
    Col low = tint(hex(0x8FB2D6), accent, 0.3), glow = tint(hex(0xF2D9C8), accent, 0.15);
    auto sky = ramp({ top, mid, low, glow }, 11);
    fillSky(c, sky, horizon);
    stars(c, r, 60, int(H * 0.3), hex(0xFFFFFF), tint(hex(0x7E8EC0), accent, 0.4));
    moon(c, r.range(W * 0.2, W * 0.8), r.range(H * 0.14, H * 0.28), H * 0.05, hex(0xFFFDF2), hex(0xD6DCEB), hex(0xC4D4F4), true, r);

    Col fog = sky[9];
    Col snowLight = hex(0xF6FAFF), snowMid = hex(0xC8D8F0), snowShade = hex(0x8FA6D0);
    Noise1D hills(r);
    double hoff = r.range(0, 100);
    for (int x = 0; x < W; ++x) {
        double yy = H * 0.60 - hills.fbm(hoff + x * 0.008, 3) * H * 0.14;
        for (int y = int(yy); y < H; ++y)
            c.set(x, y, lerp(snowMid, fog, 0.65));
    }

    struct Layer { double base; int hMin, hMax; double w; double fogAmt; int count; };
    std::vector<Layer> layers = {
        { 0.66, 14, 24, 9, 0.62, 34 },
        { 0.74, 24, 38, 14, 0.38, 22 },
        { 0.86, 44, 70, 24, 0.0, 9 },
    };
    Col darkFar = hex(0x1F3A5E), darkNear = hex(0x0C1F36);
    Noise1D ground(r);
    double goff = r.range(0, 100);
    for (size_t L = 0; L < layers.size(); ++L) {
        const Layer &ly = layers[L];
        double depth = double(L) / 2.0;
        int gb = int(H * ly.base);
        Col gcol = lerp(snowMid, fog, ly.fogAmt);
        Col gdark = lerp(snowShade, fog, ly.fogAmt);
        for (int x = 0; x < W; ++x) {
            double gy = gb + (ground.fbm(goff + double(L) * 30 + x * 0.012, 3) - 0.5) * H * 0.06;
            for (int y = int(gy); y < H; ++y) {
                double d = std::clamp((y - gy) / (H * 0.12), 0.0, 1.0);
                int b = band(d, 3, x, y);
                c.set(x, y, b == 0 ? lerp(snowLight, fog, ly.fogAmt) : (b == 1 ? gcol : gdark));
            }
        }
        std::vector<double> xs;
        for (int i = 0; i < ly.count; ++i)
            xs.push_back(r.range(-4, W + 4));
        std::sort(xs.begin(), xs.end());
        for (double cx : xs) {
            int h = r.irange(ly.hMin, ly.hMax);
            int by = gb + int(r.range(2, H * 0.05));
            Col dark = lerp(lerp(darkFar, darkNear, depth), fog, ly.fogAmt);
            Col lite = lerp(dark, hex(0x4A78A8), 0.35 * (1 - ly.fogAmt) + 0.1);
            pine(c, cx, by, h, ly.w * r.range(0.8, 1.15), dark, lite,
                 lerp(snowLight, fog, ly.fogAmt), lerp(snowMid, fog, ly.fogAmt));
        }
    }
    Noise1D drift(r);
    double doff = r.range(0, 100);
    for (int x = 0; x < W; ++x) {
        double yy = H * 0.94 - drift.fbm(doff + x * 0.02, 3) * H * 0.08;
        for (int y = int(yy); y < H; ++y)
            c.set(x, y, (y - yy) < 2 ? snowLight : (bayer(x, y) < 0.5 ? snowMid : snowLight));
    }
}

} // namespace

PixelArtProvider::PixelArtProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage PixelArtProvider::render(const QString &scene, quint32 seed, QSize out, QColor accent)
{
    if (out.width() <= 0 || out.height() <= 0)
        out = QSize(1920, 1080);
    const double scale = 180.0 / std::min(out.width(), out.height());
    const int lw = std::max(16, int(std::lround(out.width() * scale)));
    const int lh = std::max(16, int(std::lround(out.height() * scale)));

    // mix the scene name into the seed so the same seed differs between scenes
    quint32 h = seed;
    for (QChar ch : scene)
        h = h * 31u + ch.unicode();
    Rng rng(h);

    Canvas cv(lw, lh);
    if (scene == QLatin1String("city"))
        drawCity(cv, rng, accent);
    else if (scene == QLatin1String("forest"))
        drawForest(cv, rng, accent);
    else
        drawMountains(cv, rng, accent);
    return cv.img.scaled(out, Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

QImage PixelArtProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QString path = id, query;
    int q = id.indexOf(QLatin1Char('?'));
    if (q >= 0) {
        path = id.left(q);
        query = id.mid(q + 1);
    }
    const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const QString scene = parts.value(0);
    bool ok = false;
    quint32 seed = parts.value(1).toUInt(&ok);
    if (!ok) {
        seed = 0;
        for (QChar ch : parts.value(1))
            seed = seed * 131u + ch.unicode(); // stable across platforms (unlike qHash)
    }

    QColor accent;
    const QString a = QUrlQuery(query).queryItemValue(QStringLiteral("accent"), QUrl::FullyDecoded);
    if (!a.isEmpty())
        accent = QColor(a);

    QSize out = (requestedSize.width() > 0 && requestedSize.height() > 0) ? requestedSize : QSize(1920, 1080);
    if (size)
        *size = out;
    return render(scene, seed, out, accent);
}
