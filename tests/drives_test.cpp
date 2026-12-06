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

    // Ошибки UDisks2, при которых стоит перечитать MountPoints перед сдачей
    CHECK(Drives::isMountRetryError(QStringLiteral("org.freedesktop.UDisks2.Error.AlreadyMounted")));
    CHECK(Drives::isMountRetryError(QStringLiteral("org.freedesktop.UDisks2.Error.NotMounted")));
    CHECK(!Drives::isMountRetryError(QStringLiteral("org.freedesktop.UDisks2.Error.NotAuthorized")));
    CHECK(!Drives::isMountRetryError(QString()));

    // PropertiesChanged: точка монтирования и метка/размер обновляются без перезапроса
    QVariantMap entry = {
        { QStringLiteral("path"), QStringLiteral("/org/freedesktop/UDisks2/block_devices/sdb1") },
        { QStringLiteral("label"), QStringLiteral("KINGSTON") },
        { QStringLiteral("device"), QStringLiteral("sdb1") },
        { QStringLiteral("mountPoint"), QString() },
        { QStringLiteral("mountPoints"), QStringList{} },
        { QStringLiteral("size"), 1000 },
        { QStringLiteral("id"), QStringLiteral("old-id") }
    };
    const QString fsIface = QStringLiteral("org.freedesktop.UDisks2.Filesystem");
    const QString blockIface = QStringLiteral("org.freedesktop.UDisks2.Block");

    const QVariantMap mounted = Drives::applyPropertiesChange(entry, fsIface, {
        { QStringLiteral("MountPoints"), QStringList{ QStringLiteral("/run/media/u/USB") } }
    });
    CHECK(mounted.value(QStringLiteral("mountPoint")) == QStringLiteral("/run/media/u/USB"));
    CHECK(mounted.value(QStringLiteral("mountPoints")).toStringList()
          == QStringList{ QStringLiteral("/run/media/u/USB") });

    const QVariantMap unmounted = Drives::applyPropertiesChange(mounted, fsIface, {
        { QStringLiteral("MountPoints"), QStringList{} }
    });
    CHECK(unmounted.value(QStringLiteral("mountPoint")).toString().isEmpty());
    CHECK(unmounted.value(QStringLiteral("mountPoints")).toStringList().isEmpty());

    const QVariantMap relabeled = Drives::applyPropertiesChange(unmounted, blockIface, {
        { QStringLiteral("Size"), 2048 },
        { QStringLiteral("IdLabel"), QStringLiteral("NEWLABEL") }
    });
    CHECK(relabeled.value(QStringLiteral("size")).toInt() == 2048);
    CHECK(relabeled.value(QStringLiteral("label")) == QStringLiteral("NEWLABEL"));

    const QVariantMap ignored = Drives::applyPropertiesChange(entry, QStringLiteral("org.freedesktop.UDisks2.Drive"), {
        { QStringLiteral("MountPoints"), QStringList{ QStringLiteral("/tmp/x") } }
    });
    CHECK(ignored == entry);

    return 0;
}
