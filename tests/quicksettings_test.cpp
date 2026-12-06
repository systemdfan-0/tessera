#include "quicksettings.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <cmath>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using QS = QuickSettings;

    auto v = QS::parseWpctl("Volume: 0.45\n");
    CHECK(v.ok && !v.muted && qAbs(v.raw - 0.45) < 1e-9);
    v = QS::parseWpctl("Volume: 0.45 [MUTED]\n");
    CHECK(v.ok && v.muted && qAbs(v.raw - 0.45) < 1e-9);
    v = QS::parseWpctl("Volume: 1.20");
    CHECK(v.ok && qAbs(v.raw - 1.2) < 1e-9);
    CHECK(!QS::parseWpctl("").ok);
    CHECK(!QS::parseWpctl("Volume: abc").ok);
    CHECK(!QS::parseWpctl("Could not connect to PipeWire").ok);

    auto b = QS::parseBrightnessctl("intel_backlight,backlight,4800,50%,9600\n");
    CHECK(b.ok && qAbs(b.value - 0.5) < 1e-9);
    b = QS::parseBrightnessctl("tpacpi::kbd_backlight,leds,1,50%,2\namdgpu_bl1,backlight,255,100%,255\n");
    CHECK(b.ok && qAbs(b.value - 1.0) < 1e-9);   // берём первую строку класса backlight
    b = QS::parseBrightnessctl("input3::capslock,leds,0,0%,1\n");
    CHECK(!b.ok);
    CHECK(!QS::parseBrightnessctl("").ok);
    CHECK(!QS::parseBrightnessctl("garbage").ok);
    b = QS::parseBrightnessctl("x,backlight,0,0%,0\n");   // max = 0: берём проценты
    CHECK(b.ok && b.value == 0.0);

    CHECK(QS::parseNmcliRadio("enabled\n") == 1);
    CHECK(QS::parseNmcliRadio("disabled\n") == 0);
    CHECK(QS::parseNmcliRadio("") == -1);
    CHECK(QS::parseNmcliRadio("Error: NetworkManager is not running.") == -1);

    CHECK(QS::parseBluetoothctl("Controller AA:BB (public)\n\tName: x\n\tPowered: yes\n\tPairable: yes\n") == 1);
    CHECK(QS::parseBluetoothctl("Controller AA:BB (public)\n\tPowered: no\n") == 0);
    CHECK(QS::parseBluetoothctl("No default controller available\n") == -1);
    CHECK(QS::parseBluetoothctl("") == -1);

    // Клавиши мультимедиа: шаг 5 %, громкость не выше 100 %, яркость не ниже 5 %.
    CHECK(qAbs(QS::clampVolumeStep(0.50, 0.05) - 0.55) < 1e-9);
    CHECK(qAbs(QS::clampVolumeStep(0.55, -0.05) - 0.50) < 1e-9);
    CHECK(qAbs(QS::clampVolumeStep(0.98, 0.05) - 1.00) < 1e-9);
    CHECK(qAbs(QS::clampVolumeStep(0.02, -0.05) - 0.00) < 1e-9);
    CHECK(qAbs(QS::clampBrightnessStep(0.50, 0.05) - 0.55) < 1e-9);
    CHECK(qAbs(QS::clampBrightnessStep(0.99, 0.05) - 1.00) < 1e-9);
    CHECK(qAbs(QS::clampBrightnessStep(0.06, -0.05) - 0.05) < 1e-9);
    CHECK(qAbs(QS::clampBrightnessStep(0.05, -0.05) - 0.05) < 1e-9);
    CHECK(qAbs(QS::clampVolumeStep(0.5, NAN) - 0.5) < 1e-9);
    CHECK(qAbs(QS::clampBrightnessStep(0.5, NAN) - 0.5) < 1e-9);

    // Только чтение: refresh() не блокирует и не падает, даже если утилит нет
    QS qs;
    qs.refresh();
    QEventLoop loop;
    QTimer::singleShot(1500, &loop, &QEventLoop::quit);
    loop.exec();
    CHECK(qs.volume() >= 0.0 && qs.volume() <= 1.0);
    std::printf("hasVolume=%d volume=%.2f muted=%d hasBrightness=%d brightness=%.2f hasWifi=%d wifi=%d hasBluetooth=%d bluetooth=%d\n",
                qs.hasVolume(), qs.volume(), qs.muted(), qs.hasBrightness(), qs.brightness(),
                qs.hasWifi(), qs.wifi(), qs.hasBluetooth(), qs.bluetooth());
    return 0;
}
