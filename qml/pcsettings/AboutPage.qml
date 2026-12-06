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
        width: body.width
        height: Math.max(44 * page.uiScale, valueText.implicitHeight + 16 * page.uiScale)
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.faint }
        Text {
            id: labelText
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.3
            text: row.label
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            elide: Text.ElideRight
        }
        Text {
            id: valueText
            anchors.left: labelText.right
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            wrapMode: Text.WordWrap
            text: row.value
            color: Theme.fg
            font.family: Theme.font
            font.pixelSize: 16 * page.uiScale
        }
    }

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Компьютер" }
        InfoRow { label: "Имя"; value: Sys.hostName }
        InfoRow { label: "Система"; value: Sys.osName !== "" ? Sys.osName : "Linux" }
        InfoRow { label: "Ядро"; value: Sys.kernelVersion }
        InfoRow { label: "Процессор"; value: Sys.cpuModel !== "" ? Sys.cpuModel : "—" }
        InfoRow { label: "Память"; value: Sys.memText !== "" ? Sys.memText : "—" }
        InfoRow { label: "Видеоадаптер"; value: Sys.gpuModel !== "" ? Sys.gpuModel : "—" }

        Heading { text: "Tessera" }
        InfoRow { label: "Версия"; value: Shell.version }
        InfoRow { label: "Композитор"; value: InputSettings.activeCompositor === "wayfire" ? "Wayfire" : InputSettings.activeCompositor === "labwc" ? "labwc" : (InputSettings.activeCompositor || "—") }
        InfoRow { label: "Пользователь"; value: Sys.userName }
    }
}
