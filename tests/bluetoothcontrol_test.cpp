#include "bluetoothcontrol.h"

#include <QGuiApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    CHECK(BluetoothControl::deviceDisplayName("My Headphones", "WH-1000", "AA:BB") == QStringLiteral("My Headphones"));
    CHECK(BluetoothControl::deviceDisplayName("", "WH-1000", "AA:BB") == QStringLiteral("WH-1000"));
    CHECK(BluetoothControl::deviceDisplayName("", "", "AA:BB") == QStringLiteral("AA:BB"));

    BlueZManagedObjects objs;
    BlueZInterfaceMap adapterIfaces;
    adapterIfaces.insert("org.bluez.Adapter1", QVariantMap{ { "Powered", true }, { "Discovering", false } });
    objs.insert(QDBusObjectPath("/org/bluez/hci0"), adapterIfaces);

    BlueZInterfaceMap dev1;
    dev1.insert("org.bluez.Device1", QVariantMap{
        { "Address", "11:22:33:44:55:66" },
        { "Alias", "BT Speaker" },
        { "Paired", true },
        { "Connected", false }
    });
    objs.insert(QDBusObjectPath("/org/bluez/hci0/dev_11"), dev1);

    BlueZInterfaceMap dev2;
    dev2.insert("org.bluez.Device1", QVariantMap{
        { "Address", "AA:BB:CC:DD:EE:FF" },
        { "Name", "AirPods" },
        { "Paired", true },
        { "Connected", true }
    });
    objs.insert(QDBusObjectPath("/org/bluez/hci0/dev_22"), dev2);

    BlueZInterfaceMap beacon;
    beacon.insert("org.bluez.Device1", QVariantMap{
        { "Address", "99:88:77:66:55:44" },
        { "Paired", false },
        { "Connected", false }
    });
    objs.insert(QDBusObjectPath("/org/bluez/hci0/dev_beacon"), beacon);

    const BluetoothControl::ParsedState st = BluetoothControl::parseManagedObjects(objs);
    CHECK(st.hasAdapter);
    CHECK(st.powered == true);
    CHECK(st.discovering == false);
    // Безымянный неспаренный маячок отфильтрован, подключённое устройство — первым
    CHECK(st.devices.size() == 2);
    CHECK(st.devices.at(0).toMap().value("name").toString() == QStringLiteral("AirPods"));
    CHECK(st.devices.at(0).toMap().value("connected").toBool() == true);
    CHECK(st.devices.at(1).toMap().value("name").toString() == QStringLiteral("BT Speaker"));

    return 0;
}
