// Масштаб интерфейса: плотность экрана, высота и ручной выбор.
#include <cmath>
#include <cstdio>
#include "uiscale.h"

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

int main()
{
    using namespace UiScale;
    // 24" 1080p (~92 dpi) — как раньше, 1.0.
    CHECK(near(automatic(92, 1080), 1.0));
    // 27" 1440p без масштаба (~109 dpi): больше не раздувается до 1.33.
    CHECK(near(automatic(109, 1440), 1.05));
    // 15,6" 1080p без масштаба (~141 dpi): крупнее, ~125 % как в Windows.
    CHECK(near(automatic(141, 1080), 1.2));
    // 4K 27" с масштабом 2: логически 1080p и ~82 dpi — снизу ограничено 0.9.
    CHECK(near(automatic(82, 1080), 0.9));
    // 14" 1366x768 (~112 dpi): раньше 0.71, теперь 1.0 (ограничено высотой).
    CHECK(near(automatic(112, 768), 1.0));
    // 13" 1080p с масштабом 1.5: логически 1280x720 — высота ограничивает до 0.95.
    CHECK(near(automatic(113, 720), 0.95));
    // Совсем низкий экран — не меньше 0.75.
    CHECK(near(automatic(96, 480), 0.75));
    // Плотность неизвестна (VM, 0 мм, мусор) — 1.0, если хватает высоты.
    CHECK(near(automatic(0, 1080), 1.0));
    CHECK(near(automatic(1000, 1080), 1.0));
    CHECK(near(automatic(0, 0), 1.0));
    // Очень плотный экран без масштаба — не больше 1.5.
    CHECK(near(automatic(300, 2160), 1.5));

    // Ручной выбор
    CHECK(near(resolve(QStringLiteral("auto"), 141, 1080), 1.2));
    CHECK(near(resolve(QString(), 141, 1080), 1.2));
    CHECK(near(resolve(QStringLiteral("110"), 141, 1080), 1.1));
    CHECK(near(resolve(QStringLiteral("125"), 92, 768), 1.25));
    CHECK(near(resolve(QStringLiteral("10"), 92, 1080), 0.75));
    CHECK(near(resolve(QStringLiteral("900"), 92, 1080), 2.0));
    CHECK(near(resolve(QStringLiteral("abc"), 92, 1080), 1.0));

    std::puts("uiscale: ok");
    return 0;
}
