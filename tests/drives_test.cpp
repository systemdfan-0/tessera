#include "drives.h"

#include <QCoreApplication>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static QVariantMap drive(const QString &bus, bool removable, bool optical = false, bool ejectable = false)
{
    return {
        { QStringLiteral("ConnectionBus"), bus },
        { QStringLiteral("Removable"), removable },
        { QStringLiteral("Optical"), optical },
        { QStringLiteral("Ejectable"), ejectable }
    };
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // Определение съёмного/USB носителя по свойствам org.freedesktop.UDisks2.Drive
    CHECK(Drives::isRemovableDrive(drive(QStringLiteral("usb"), false)));
    CHECK(Drives::isRemovableDrive(drive(QStringLiteral("sdio"), false)));
    CHECK(Drives::isRemovableDrive(drive(QStringLiteral("mmc"), false)));
    CHECK(Drives::isRemovableDrive(drive(QStringLiteral("sata"), true)));
    CHECK(Drives::isRemovableDrive(drive(QStringLiteral("sata"), false, true, true)));
    CHECK(!Drives::isRemovableDrive(drive(QStringLiteral("sata"), false)));
    CHECK(!Drives::isRemovableDrive({}));

    // Системные и игнорируемые разделы не предлагаем
    const QVariantMap usb = drive(QStringLiteral("usb"), false);
    QVariantMap block = { { QStringLiteral("HintIgnore"), false },
                          { QStringLiteral("HintSystem"), false } };
    CHECK(Drives::shouldOfferMount(usb, block));

    QVariantMap systemBlock = block;
    systemBlock.insert(QStringLiteral("HintSystem"), true);
    CHECK(!Drives::shouldOfferMount(usb, systemBlock));

    QVariantMap ignoredBlock = block;
    ignoredBlock.insert(QStringLiteral("HintIgnore"), true);
    CHECK(!Drives::shouldOfferMount(usb, ignoredBlock));

    CHECK(!Drives::shouldOfferMount(drive(QStringLiteral("sata"), false), block));

    // Подпись диска: IdLabel, затем имя устройства, затем путь объекта
    QVariantMap labeled = { { QStringLiteral("IdLabel"), QStringLiteral("KINGSTON") },
                            { QStringLiteral("Device"), QByteArray("/dev/sdb1") } };
    CHECK(Drives::driveLabel(labeled) == QStringLiteral("KINGSTON"));

    QVariantMap unlabeled = { { QStringLiteral("Device"), QByteArray("/dev/sdb1") } };
    CHECK(Drives::driveLabel(unlabeled) == QStringLiteral("sdb1"));

    QVariantMap emptyBlock;
    CHECK(Drives::driveLabel(emptyBlock, QStringLiteral("/org/freedesktop/UDisks2/block_devices/sdc1"))
          == QStringLiteral("sdc1"));
    CHECK(Drives::driveLabel({}) == QStringLiteral("Съёмный диск"));

    // Текст уведомления по-русски
    CHECK(Drives::notificationSummary(QStringLiteral("KINGSTON"))
          == QStringLiteral("Подключён диск KINGSTON"));
    CHECK(Drives::notificationSummary(QString())
          == QStringLiteral("Подключён диск Съёмный диск"));

    // Первая точка монтирования из разных представлений aay / as / строка
    CHECK(Drives::firstMountPoint(QStringLiteral("/mnt/usb")) == QStringLiteral("/mnt/usb"));
    CHECK(Drives::firstMountPoint(QStringList({ QStringLiteral("/media/u/USB") }))
          == QStringLiteral("/media/u/USB"));
    CHECK(Drives::firstMountPoint(QVariantList{
              QVariant(),
              QVariant::fromValue(QByteArray("/run/media/u/USB")) })
          == QStringLiteral("/run/media/u/USB"));
    CHECK(Drives::firstMountPoint(QVariant()).isEmpty());

    // Имя устройства без каталога /dev
    CHECK(Drives::deviceBaseName(QVariant::fromValue(QByteArray("/dev/sdb1"))) == QStringLiteral("sdb1"));
    CHECK(Drives::deviceBaseName(QStringLiteral("/dev/disk/by-label/DATA")) == QStringLiteral("DATA"));
    CHECK(Drives::deviceBaseName(QVariant()).isEmpty());

    return 0;
}
