#include "networkcontrol.h"

#include <QGuiApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    // Дедупликация и сортировка точек доступа
    const QVariantList raw{
        QVariantMap{ { "ssid", "" }, { "apPath", "/ap/0" }, { "strength", 99 }, { "secured", false }, { "active", false }, { "saved", false } },
        QVariantMap{ { "ssid", "CafeWiFi" }, { "apPath", "/ap/1" }, { "strength", 40 }, { "secured", false }, { "active", false }, { "saved", false } },
        QVariantMap{ { "ssid", "HomeNet" }, { "apPath", "/ap/2" }, { "strength", 65 }, { "secured", true }, { "active", false }, { "saved", true } },
        QVariantMap{ { "ssid", "HomeNet" }, { "apPath", "/ap/3" }, { "strength", 85 }, { "secured", true }, { "active", false }, { "saved", false } },
        QVariantMap{ { "ssid", "WorkNet" }, { "apPath", "/ap/4" }, { "strength", 55 }, { "secured", true }, { "active", true }, { "saved", true } }
    };

    const QVariantList clean = NetworkControl::deduplicateAccessPoints(raw);
    CHECK(clean.size() == 3);
    // Активная сеть первая, затем по убыванию сигнала
    CHECK(clean.at(0).toMap().value("ssid").toString() == QStringLiteral("WorkNet"));
    CHECK(clean.at(1).toMap().value("ssid").toString() == QStringLiteral("HomeNet"));
    CHECK(clean.at(1).toMap().value("strength").toInt() == 85);
    CHECK(clean.at(1).toMap().value("saved").toBool() == true);
    CHECK(clean.at(2).toMap().value("ssid").toString() == QStringLiteral("CafeWiFi"));

    // Сборка настроек подключения для защищённой и открытой сети
    const NMSettingsMap sec = NetworkControl::buildWifiConnectionSettings(QStringLiteral("HomeNet"), QStringLiteral("secret123"), true);
    CHECK(sec.value("connection").value("id").toString() == QStringLiteral("HomeNet"));
    CHECK(sec.value("802-11-wireless").value("ssid").toByteArray() == QByteArray("HomeNet"));
    CHECK(sec.value("802-11-wireless-security").value("key-mgmt").toString() == QStringLiteral("wpa-psk"));
    CHECK(sec.value("802-11-wireless-security").value("psk").toString() == QStringLiteral("secret123"));

    const NMSettingsMap open = NetworkControl::buildWifiConnectionSettings(QStringLiteral("CafeWiFi"), QString(), false);
    CHECK(!open.contains("802-11-wireless-security"));

    return 0;
}
