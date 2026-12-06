#include "displays.h"
#include "inputsettings.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <cmath>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static QVariantMap outputByName(const QVariantList &outputs, const QString &name)
{
    for (const QVariant &entry : outputs) {
        const QVariantMap output = entry.toMap();
        if (output.value(QStringLiteral("name")).toString() == name)
            return output;
    }
    return {};
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // Реалистичный ответ wlr-randr --json: ноутбучная панель eDP-1 (60/144 Гц,
    // есть дубликат режима) и выключенный внешний HDMI-A-1 (60/75 Гц).
    const QByteArray fixture = R"JSON([
  {
    "name": "eDP-1",
    "description": "BOE 0x095F (eDP-1)",
    "make": "BOE",
    "model": "0x095F",
    "serial": null,
    "physical_size": { "width": 344, "height": 194 },
    "enabled": true,
    "modes": [
      { "width": 2560, "height": 1600, "refresh": 60.000000, "preferred": true, "current": true },
      { "width": 2560, "height": 1600, "refresh": 144.000000, "preferred": false, "current": false },
      { "width": 2560, "height": 1600, "refresh": 144.000000, "preferred": false, "current": false },
      { "width": 1920, "height": 1200, "refresh": 60.000000, "preferred": false, "current": false }
    ],
    "position": { "x": 0, "y": 0 },
    "transform": "normal",
    "scale": 1.250000,
    "adaptive_sync": false
  },
  {
    "name": "HDMI-A-1",
    "description": "",
    "make": "Dell Inc.",
    "model": "DELL U2419H",
    "serial": null,
    "physical_size": { "width": 527, "height": 296 },
    "enabled": false,
    "modes": [
      { "width": 1920, "height": 1080, "refresh": 60.000000, "preferred": false, "current": false },
      { "width": 1920, "height": 1080, "refresh": 75.000000, "preferred": false, "current": false }
    ],
    "position": { "x": 2560, "y": 0 },
    "transform": "flipped-90",
    "scale": 1.000000,
    "adaptive_sync": true
  }
])JSON";

    bool ok = false;
    const QVariantList outputs = Displays::parseOutputs(fixture, &ok);
    CHECK(ok);
    CHECK(outputs.size() == 2);

    const QVariantMap laptop = outputByName(outputs, QStringLiteral("eDP-1"));
    CHECK(!laptop.isEmpty());
    CHECK(laptop.value(QStringLiteral("description")).toString()
          == QStringLiteral("BOE 0x095F (eDP-1)"));
    CHECK(laptop.value(QStringLiteral("enabled")).toBool());
    CHECK(laptop.value(QStringLiteral("adaptiveSync")).isValid());
    CHECK(!laptop.value(QStringLiteral("adaptiveSync")).toBool());
    CHECK(std::abs(laptop.value(QStringLiteral("scale")).toDouble() - 1.25) < 0.001);

    const QVariantMap laptopCurrent = laptop.value(QStringLiteral("current")).toMap();
    CHECK(laptopCurrent.value(QStringLiteral("width")).toInt() == 2560);
    CHECK(laptopCurrent.value(QStringLiteral("height")).toInt() == 1600);
    CHECK(std::abs(laptopCurrent.value(QStringLiteral("refresh")).toDouble() - 60.0) < 0.001);
    CHECK(laptopCurrent.value(QStringLiteral("preferred")).toBool());

    // Дубликаты удалены; сортировка: разрешение по убыванию, затем частота.
    const QVariantList laptopModes = laptop.value(QStringLiteral("modes")).toList();
    CHECK(laptopModes.size() == 3);
    CHECK(laptopModes.at(0).toMap().value(QStringLiteral("refresh")).toDouble() == 144.0);
    CHECK(laptopModes.at(1).toMap().value(QStringLiteral("refresh")).toDouble() == 60.0);
    CHECK(laptopModes.at(2).toMap().value(QStringLiteral("width")).toInt() == 1920);
    CHECK(laptopModes.at(2).toMap().value(QStringLiteral("height")).toInt() == 1200);

    const QVariantMap external = outputByName(outputs, QStringLiteral("HDMI-A-1"));
    CHECK(!external.isEmpty());
    CHECK(!external.value(QStringLiteral("enabled")).toBool());
    // Пустое description собирается из make + model.
    CHECK(external.value(QStringLiteral("description")).toString()
          == QStringLiteral("Dell Inc. DELL U2419H"));
    const QVariantList externalModes = external.value(QStringLiteral("modes")).toList();
    CHECK(externalModes.size() == 2);
    CHECK(externalModes.at(0).toMap().value(QStringLiteral("refresh")).toDouble() == 75.0);
    CHECK(externalModes.at(1).toMap().value(QStringLiteral("refresh")).toDouble() == 60.0);

    // Подписи частоты: до двух знаков, без хвостовых нулей, с запятой.
    CHECK(Displays::formatRefresh(60.0) == QStringLiteral("60 Гц"));
    CHECK(Displays::formatRefresh(144.0) == QStringLiteral("144 Гц"));
    CHECK(Displays::formatRefresh(59.951) == QStringLiteral("59,95 Гц"));
    CHECK(Displays::formatRefresh(59.94) == QStringLiteral("59,94 Гц"));
    CHECK(Displays::formatRefresh(119.88) == QStringLiteral("119,88 Гц"));

    // Hz → mHz для mode = WxH@<mHz> и аргумента wlr-randr.
    CHECK(Displays::refreshMilliHz(60.0) == 60000);
    CHECK(Displays::refreshMilliHz(59.951) == 59951);
    CHECK(Displays::refreshMilliHz(144.0) == 144000);
    CHECK(Displays::refreshMilliHz(0.0) == 0);
    CHECK(Displays::modeArgument(1920, 1080, 144.0) == QStringLiteral("1920x1080@144"));
    CHECK(Displays::modeArgument(1920, 1080, 59.951) == QStringLiteral("1920x1080@59.951"));
    CHECK(Displays::modeArgument(1920, 1080, 59.94) == QStringLiteral("1920x1080@59.94"));
    CHECK(Displays::modeArgument(1280, 720, 0.0) == QStringLiteral("1280x720"));

    // wlr-randr (flipped-90) ↔ Wayfire (90_flipped)
    CHECK(Displays::wayfireTransform(QStringLiteral("normal")) == QStringLiteral("normal"));
    CHECK(Displays::wayfireTransform(QStringLiteral("270")) == QStringLiteral("270"));
    CHECK(Displays::wayfireTransform(QStringLiteral("flipped")) == QStringLiteral("flipped"));
    CHECK(Displays::wayfireTransform(QStringLiteral("flipped-90")) == QStringLiteral("90_flipped"));
    CHECK(Displays::wayfireTransform(QStringLiteral("flipped-180")) == QStringLiteral("180_flipped"));
    CHECK(Displays::wayfireTransform(QStringLiteral("flipped-270")) == QStringLiteral("270_flipped"));
    CHECK(Displays::wlrTransform(QStringLiteral("normal")) == QStringLiteral("normal"));
    CHECK(Displays::wlrTransform(QStringLiteral("90_flipped")) == QStringLiteral("flipped-90"));
    CHECK(Displays::wlrTransform(QStringLiteral("270_flipped")) == QStringLiteral("flipped-270"));

    // Запись [output:NAME] в wayfire.ini: mode в mHz, масштаб и имя Wayfire.
    const QString baseIni = QStringLiteral(
        "# Пользовательский комментарий\n"
        "[core]\n"
        "plugins = animate command\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n");
    const QString withOutput = Displays::updateWayfireOutputSection(
        baseIni, QStringLiteral("eDP-1"), 2560, 1600, 59.951, 1.25,
        QStringLiteral("flipped-90"));
    CHECK(withOutput.contains(QStringLiteral("# Пользовательский комментарий")));
    CHECK(withOutput.contains(QStringLiteral("[output:eDP-1]")));
    CHECK(withOutput.contains(QStringLiteral("mode = 2560x1600@59951")));
    CHECK(withOutput.contains(QStringLiteral("scale = 1.25")));
    CHECK(withOutput.contains(QStringLiteral("transform = 90_flipped")));

    // Повторная запись обновляет ту же секцию, а не плодит дубликаты.
    const QString updatedOutput = Displays::updateWayfireOutputSection(
        withOutput, QStringLiteral("eDP-1"), 1920, 1200, 60.0, 1.0,
        QStringLiteral("normal"));
    CHECK(updatedOutput.count(QStringLiteral("[output:eDP-1]")) == 1);
    CHECK(updatedOutput.contains(QStringLiteral("mode = 1920x1200@60000")));
    CHECK(updatedOutput.contains(QStringLiteral("scale = 1")));
    CHECK(updatedOutput.contains(QStringLiteral("transform = normal")));
    CHECK(!updatedOutput.contains(QStringLiteral("2560x1600@59951")));

    // Миграция конфига Wayfire сохраняет неизвестную секцию [output:NAME]
    // вместе с регистром имени выхода.
    const QString systemIni = QStringLiteral(
        "# Системный шаблон\n"
        "# tessera-config-version = 3\n\n"
        "[core]\n"
        "plugins = animate command decoration\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec tessera-shell show'\n");
    const QString userIni = QStringLiteral(
        "# Старый пользовательский файл\n"
        "[core]\n"
        "plugins = animate command decoration\n\n"
        "[autostart]\n"
        "1_shell = sh -c 'exec old-shell'\n\n"
        "[output:eDP-1]\n"
        "mode = 2560x1600@60000\n"
        "scale = 1.25\n"
        "transform = 90_flipped\n");

    const QString rebased = InputSettings::rebaseWayfireIni(userIni, systemIni);
    CHECK(rebased.contains(QStringLiteral("tessera-config-version = 3")));
    CHECK(rebased.contains(QStringLiteral("[output:eDP-1]")));
    CHECK(rebased.contains(QStringLiteral("mode = 2560x1600@60000")));
    CHECK(rebased.contains(QStringLiteral("scale = 1.25")));
    CHECK(rebased.contains(QStringLiteral("transform = 90_flipped")));
    CHECK(!rebased.contains(QStringLiteral("old-shell")));

    QTemporaryDir migrationDir;
    CHECK(migrationDir.isValid());
    const QString userPath = migrationDir.filePath(QStringLiteral("wayfire.ini"));
    const QString systemPath = migrationDir.filePath(QStringLiteral("system-wayfire.ini"));
    {
        QFile file(systemPath);
        CHECK(file.open(QIODevice::WriteOnly));
        file.write(systemIni.toUtf8());
    }
    {
        QFile file(userPath);
        CHECK(file.open(QIODevice::WriteOnly));
        file.write(userIni.toUtf8());
    }

    const InputSettings::WayfireMigrationResult result =
        InputSettings::migrateUserWayfireIni(userPath, systemPath);
    CHECK(result.ok());
    CHECK(result.action == InputSettings::WayfireMigrationAction::Migrated);
    {
        QFile file(userPath);
        CHECK(file.open(QIODevice::ReadOnly));
        const QString migrated = QString::fromUtf8(file.readAll());
        CHECK(migrated.contains(QStringLiteral("[output:eDP-1]")));
        CHECK(migrated.contains(QStringLiteral("mode = 2560x1600@60000")));
        CHECK(migrated.contains(QStringLiteral("scale = 1.25")));
        CHECK(migrated.contains(QStringLiteral("transform = 90_flipped")));
    }

    return 0;
}
