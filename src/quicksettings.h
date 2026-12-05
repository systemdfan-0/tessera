#pragma once
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include "singleton.h"

// Быстрые настройки: громкость, яркость, Wi-Fi, Bluetooth.
// Всё через консольные утилиты (wpctl, brightnessctl, nmcli, bluetoothctl),
// асинхронно, без root; интерфейс никогда не блокируется.
class QuickSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool hasVolume READ hasVolume NOTIFY changed)
    Q_PROPERTY(double volume READ volume NOTIFY changed)
    Q_PROPERTY(double volumeRaw READ volumeRaw NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(bool hasBrightness READ hasBrightness NOTIFY changed)
    Q_PROPERTY(double brightness READ brightness NOTIFY changed)
    Q_PROPERTY(bool hasWifi READ hasWifi NOTIFY changed)
    Q_PROPERTY(bool wifi READ wifi NOTIFY changed)
    Q_PROPERTY(bool hasBluetooth READ hasBluetooth NOTIFY changed)
    Q_PROPERTY(bool bluetooth READ bluetooth NOTIFY changed)
public:
    TESSERA_SINGLETON(QuickSettings)
    QuickSettings();

    // Результаты разбора вывода утилит (чистые функции — их проверяют тесты)
    struct Volume { bool ok = false; double raw = 0; bool muted = false; };
    struct Brightness { bool ok = false; double value = 0; };   // value 0..1
    static Volume parseWpctl(const QString &out);
    static Brightness parseBrightnessctl(const QString &out);
    // 1 = включено, 0 = выключено, -1 = не удалось разобрать
    static int parseNmcliRadio(const QString &out);
    static int parseBluetoothctl(const QString &out);

    bool active() const { return m_timer.isActive(); }
    void setActive(bool a);
    bool hasVolume() const { return m_hasVolume; }
    double volume() const { return qBound(0.0, m_volumeRaw, 1.0); }
    double volumeRaw() const { return m_volumeRaw; }
    bool muted() const { return m_muted; }
    bool hasBrightness() const { return m_hasBrightness; }
    double brightness() const { return m_brightness; }
    bool hasWifi() const { return m_hasWifi; }
    bool wifi() const { return m_wifi; }
    bool hasBluetooth() const { return m_hasBluetooth; }
    bool bluetooth() const { return m_bluetooth; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setVolume(double v);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void setBrightness(double v);
    Q_INVOKABLE void setWifi(bool on);
    Q_INVOKABLE void setBluetooth(bool on);

signals:
    void changed();
    void activeChanged();

private:
    using Done = std::function<void(bool ok, const QString &out)>;
    // Запускает утилиту, если она установлена; иначе вызывает done(false)
    static void run(const QString &tool, const QStringList &args, Done done);
    static bool have(const QString &tool);

    void readVolume();
    void readBrightness();
    void readWifi();
    void readBluetooth();
    void pumpVolume();
    void pumpBrightness();

    QTimer m_timer;
    bool m_hasVolume = false, m_muted = false;
    double m_volumeRaw = 0;
    bool m_hasBrightness = false;
    double m_brightness = 0;
    bool m_hasWifi = false, m_wifi = false;
    bool m_hasBluetooth = false, m_bluetooth = false;

    // Склейка частых вызовов (перетаскивание ползунка): один процесс, побеждает последнее значение
    bool m_volBusy = false, m_volPending = false;
    double m_volWanted = 0;
    bool m_briBusy = false, m_briPending = false;
    double m_briWanted = 0;
    bool m_reading[4] = { false, false, false, false };
};
