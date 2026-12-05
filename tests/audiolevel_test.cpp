#include "audiolevel.h"

#include <QCoreApplication>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static std::vector<int16_t> sine(double hz, double amp, double sec)
{
    std::vector<int16_t> v(size_t(sec * LevelMeter::kRate));
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = int16_t(amp * 32767 * std::sin(2 * M_PI * hz * double(i) / LevelMeter::kRate));
    return v;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    if (app.arguments().contains(QStringLiteral("--smoke"))) { // живой запуск на 5 с: ./audiolevel-test --smoke
        AudioLevel *l = AudioLevel::instance();
        int n = 0, b = 0;
        double mx = 0, mb = 0;
        std::printf("available=%d\n", l->available());
        QObject::connect(l, &AudioLevel::levelChanged, [&] {
            ++n;
            mx = std::max(mx, l->level());
            mb = std::max(mb, l->bass());
            if (n % 30 == 0)
                std::printf("level=%.3f bass=%.3f\n", l->level(), l->bass());
        });
        QObject::connect(l, &AudioLevel::beat, [&] { ++b; });
        l->setActive(true);
        std::printf("running=%d\n", l->running());
        QTimer::singleShot(5000, [&] {
            std::printf("emits=%d beats=%d maxLevel=%.3f maxBass=%.3f\n", n, b, mx, mb);
            l->setActive(false);
            std::printf("running=%d\n", l->running());
            QTimer::singleShot(600, [&] { std::printf("after decay level=%.3f\n", l->level()); app.quit(); });
        });
        return app.exec();
    }

    { // тишина → 0
        LevelMeter m;
        std::vector<int16_t> z(LevelMeter::kRate * 2, 0);
        m.feed(z.data(), int(z.size()));
        CHECK(m.level() < 0.01 && m.bass() < 0.01 && m.beats() == 0);
    }
    { // громкая синусоида → высокий уровень
        LevelMeter m;
        auto s = sine(440, 0.9, 1.0);
        m.feed(s.data(), int(s.size()));
        std::printf("loud level=%.2f\n", m.level());
        CHECK(m.level() > 0.85);
    }
    { // тон 4 кГц → бас низкий
        LevelMeter m;
        auto s = sine(4000, 0.9, 1.0);
        m.feed(s.data(), int(s.size()));
        std::printf("4k level=%.2f bass=%.2f\n", m.level(), m.bass());
        CHECK(m.level() > 0.8 && m.bass() < 0.2);
    }
    { // 60 Гц: пачки по 100 мс каждые 500 мс → биты
        LevelMeter m;
        const int sr = LevelMeter::kRate;
        auto burst = sine(60, 0.8, 0.1);
        std::vector<int16_t> gap(size_t(sr * 0.4), 0);
        for (int i = 0; i < 8; ++i) {
            m.feed(burst.data(), int(burst.size()));
            m.feed(gap.data(), int(gap.size()));
        }
        std::printf("beats=%d bass=%.2f\n", m.beats(), m.bass());
        CHECK(m.beats() >= 6 && m.beats() <= 9);
    }
    { // непрерывный бас — не бит (кроме начала)
        LevelMeter m;
        auto s = sine(60, 0.8, 5.0);
        m.feed(s.data(), int(s.size()));
        std::printf("steady beats=%d\n", m.beats());
        CHECK(m.beats() <= 2);
    }
    { // синглтон создаётся неактивным
        AudioLevel *a = AudioLevel::instance();
        CHECK(!a->active() && !a->running() && a->level() == 0);
    }
    std::puts("ok");
    return 0;
}
