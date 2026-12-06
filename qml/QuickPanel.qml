import QtQuick
import Tessera
import Tessera.Core

// «Параметры» из Charms: громкость, яркость, Wi-Fi, Bluetooth и питание
Rectangle {
    id: qp
    property real uiScale: 1
    property bool open: false
    property string confirm: ""
    signal back()
    signal personalize()
    signal pcSettings()
    color: Theme.surface
    onOpenChanged: { QuickSettings.active = open; confirm = "" }

    MouseArea { anchors.fill: parent }
    // Внутренний край боковой панели — полоса акцента («Плитка и край»).
    Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: Theme.edgeLine; color: Theme.accent; z: 100 }

    component Level: Column {
        id: lv
        property string label
        property real value
        property bool muted: false
        signal moved(real v)
        signal glyphClicked()
        width: parent.width
        spacing: 8 * qp.uiScale
        Text { text: lv.label + " · " + Math.round(lv.value * 100) + "%" + (lv.muted ? " · без звука" : ""); color: Theme.fg; font.family: Theme.font; font.pixelSize: 17 * qp.uiScale }
        Item {
            width: parent.width; height: 30 * qp.uiScale
            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 6 * qp.uiScale; color: Theme.faint }
            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: lv.value * parent.width; height: 6 * qp.uiScale; color: lv.muted ? Theme.dim : Theme.accent }
            Rectangle { x: lv.value * (parent.width - width); anchors.verticalCenter: parent.verticalCenter; width: 12 * qp.uiScale; height: 26 * qp.uiScale; color: Theme.fg }
            MouseArea {
                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                function at(x) { lv.moved(Math.max(0, Math.min(1, x / width))) }
                onPressed: (m) => at(m.x)
                onPositionChanged: (m) => { if (pressed) at(m.x) }
            }
            Accessible.role: Accessible.Slider
            Accessible.name: lv.label
        }
    }

    component Switch: Rectangle {
        id: sw
        property string label
        property bool on
        signal toggled()
        width: (body.width - 8 * qp.uiScale) / 2
        height: 72 * qp.uiScale
        color: on ? Theme.accent : Qt.rgba(1, 1, 1, 0.08)
        Text { x: 12 * qp.uiScale; y: 10 * qp.uiScale; text: sw.label; color: Theme.fg; font.family: Theme.font; font.pixelSize: 17 * qp.uiScale }
        Text { x: 12 * qp.uiScale; anchors.bottom: parent.bottom; anchors.bottomMargin: 10 * qp.uiScale; text: sw.on ? "Вкл." : "Выкл."; color: Theme.dim; font.family: Theme.font; font.pixelSize: 14 * qp.uiScale }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: sw.toggled() }
        Accessible.role: Accessible.CheckBox
        Accessible.name: label
        Accessible.checked: on
    }

    Rectangle {
        id: head
        width: parent.width; height: 86 * qp.uiScale
        color: Theme.accent
        RoundButton {
            x: 22 * qp.uiScale; anchors.verticalCenter: parent.verticalCenter
            size: 32 * qp.uiScale; glyph: "M14 6l-6 6 6 6"; accessibleName: "Назад"
            onClicked: qp.back()
        }
        Text {
            x: 72 * qp.uiScale; anchors.verticalCenter: parent.verticalCenter
            text: "Параметры"; color: Theme.fg
            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 28 * qp.uiScale
        }
    }

    Column {
        id: body
        anchors.top: head.bottom; anchors.topMargin: 22 * qp.uiScale
        x: 28 * qp.uiScale
        width: parent.width - 56 * qp.uiScale
        spacing: 22 * qp.uiScale

        Level {
            visible: QuickSettings.hasVolume
            label: "Громкость"
            value: QuickSettings.volume
            muted: QuickSettings.muted
            onMoved: (v) => QuickSettings.setVolume(v)
        }
        Text {
            visible: QuickSettings.hasVolume
            text: QuickSettings.muted ? "Включить звук" : "Выключить звук"
            color: Theme.dim; font.family: Theme.font; font.pixelSize: 15 * qp.uiScale; font.underline: true
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: QuickSettings.toggleMute() }
        }
        Level {
            visible: QuickSettings.hasBrightness
            label: "Яркость"
            value: QuickSettings.brightness
            onMoved: (v) => QuickSettings.setBrightness(v)
        }
        Flow {
            width: body.width
            spacing: 8 * qp.uiScale
            Switch { visible: QuickSettings.hasWifi; label: "Wi-Fi"; on: QuickSettings.wifi; onToggled: QuickSettings.setWifi(!QuickSettings.wifi) }
            Switch { visible: QuickSettings.hasBluetooth; label: "Bluetooth"; on: QuickSettings.bluetooth; onToggled: QuickSettings.setBluetooth(!QuickSettings.bluetooth) }
            Switch { label: "Звуки Пуска"; on: Store.settings.sounds !== false; onToggled: Store.set("sounds", !(Store.settings.sounds !== false)) }
            Switch { label: "Снег"; on: Theme.snow; onToggled: Store.set("snow", Theme.snow ? "off" : "always") }
        }
        Text {
            text: "Персонализация…"
            color: Theme.fg; font.family: Theme.font; font.pixelSize: 17 * qp.uiScale
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: qp.personalize() }
        }
        Text {
            text: "Параметры ПК…"
            color: Theme.fg; font.family: Theme.font; font.pixelSize: 17 * qp.uiScale
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: qp.pcSettings() }
        }
    }

    // питание: второй щелчок подтверждает
    Row {
        anchors.bottom: parent.bottom; anchors.bottomMargin: 28 * qp.uiScale
        x: 28 * qp.uiScale
        spacing: 8 * qp.uiScale
        Repeater {
            model: [{ id: "suspend", text: "Сон" }, { id: "reboot", text: "Перезагрузка" }, { id: "poweroff", text: "Выключение" }]
            delegate: Rectangle {
                required property var modelData
                readonly property bool asking: qp.confirm === modelData.id
                width: (qp.width - 56 * qp.uiScale - 16 * qp.uiScale) / 3
                height: 44 * qp.uiScale
                color: asking ? "#C8432B" : pa.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.06)
                Text {
                    anchors.centerIn: parent
                    text: parent.asking ? "Точно?" : modelData.text
                    color: Theme.fg; font.family: Theme.font; font.pixelSize: 15 * qp.uiScale
                }
                MouseArea {
                    id: pa
                    anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (modelData.id === "suspend" || qp.confirm === modelData.id) { qp.confirm = ""; Launcher.power(modelData.id) }
                        else qp.confirm = modelData.id
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: modelData.text
            }
        }
    }
}
