import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// О системе: ОС, ядро, процессор, память, видеоадаптер и версия Tessera.
Flickable {
    id: page
    property real uiScale: 1
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    component InfoRow: Item {
        id: row
        property string label
        property string value
        width: parent ? parent.width : 300
        height: Math.max(52 * page.uiScale, valueText.implicitHeight + 20 * page.uiScale)
        Rectangle { visible: row.y > 0; width: parent.width; height: 1; color: Theme.line }
        Text {
            id: labelText
            anchors.left: parent.left
            anchors.leftMargin: 20 * page.uiScale
            anchors.verticalCenter: parent.verticalCenter
            width: (parent.width - 40 * page.uiScale) * 0.3
            text: row.label
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
            elide: Text.ElideRight
        }
        Text {
            id: valueText
            anchors.left: labelText.right
            anchors.leftMargin: 12 * page.uiScale
            anchors.right: parent.right
            anchors.rightMargin: 20 * page.uiScale
            anchors.verticalCenter: parent.verticalCenter
            wrapMode: Text.WordWrap
            text: row.value
            color: Theme.fg
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
    }

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Heading { uiScale: page.uiScale; text: "Компьютер" }
        SettingsCard {
            uiScale: page.uiScale
            InfoRow { label: "Имя"; value: Sys.hostName }
            InfoRow { label: "Система"; value: Sys.osName !== "" ? Sys.osName : "Linux" }
            InfoRow { label: "Ядро"; value: Sys.kernelVersion }
            InfoRow { label: "Процессор"; value: Sys.cpuModel !== "" ? Sys.cpuModel : "—" }
            InfoRow { label: "Память"; value: Sys.memText !== "" ? Sys.memText : "—" }
            InfoRow { label: "Видеоадаптер"; value: Sys.gpuModel !== "" ? Sys.gpuModel : "—" }
        }

        Heading { uiScale: page.uiScale; text: "Tessera" }
        SettingsCard {
            uiScale: page.uiScale
            InfoRow { label: "Версия"; value: Shell.version }
            InfoRow { label: "Композитор"; value: InputSettings.activeCompositor === "wayfire" ? "Wayfire" : InputSettings.activeCompositor === "labwc" ? "labwc" : (InputSettings.activeCompositor || "—") }
            InfoRow { label: "Пользователь"; value: Sys.userName }
        }
    }
}
