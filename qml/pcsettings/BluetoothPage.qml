import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Bluetooth: адаптер, поиск, сопряжение и подключённые устройства через BlueZ.
Flickable {
    id: page
    property real uiScale: 1
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    Component.onCompleted: BluetoothControl.refresh()

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Адаптер" }
        Text {
            visible: !BluetoothControl.available
            width: body.width
            wrapMode: Text.WordWrap
            text: "Bluetooth недоступен — адаптер не найден или служба BlueZ не запущена."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Row {
            visible: BluetoothControl.available
            spacing: 8 * page.uiScale
            MetroButton {
                uiScale: page.uiScale
                text: BluetoothControl.powered ? "Выключить Bluetooth" : "Включить Bluetooth"
                onClicked: BluetoothControl.setPowered(!BluetoothControl.powered)
            }
            MetroButton {
                uiScale: page.uiScale
                visible: BluetoothControl.powered
                text: BluetoothControl.discovering ? "Остановить поиск" : "Поиск устройств"
                onClicked: BluetoothControl.setDiscovering(!BluetoothControl.discovering)
            }
            MetroButton {
                uiScale: page.uiScale
                visible: BluetoothControl.powered
                text: "Обновить"
                onClicked: BluetoothControl.refresh()
            }
        }
        Text {
            visible: BluetoothControl.lastError !== ""
            width: body.width
            wrapMode: Text.WordWrap
            topPadding: 8 * page.uiScale
            text: BluetoothControl.lastError
            color: "#FF9A9A"
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
        Rectangle {
            visible: BluetoothControl.confirmPasskey !== ""
            width: body.width
            height: 82 * page.uiScale
            color: Theme.surfaceRaised
            border.width: 1
            border.color: Theme.accent
            Column {
                anchors.fill: parent
                anchors.margins: 10 * page.uiScale
                spacing: 6 * page.uiScale
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: "Сопряжение с " + BluetoothControl.confirmDeviceName + " · код " + BluetoothControl.confirmPasskey
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: 15 * page.uiScale
                }
                Row {
                    spacing: 8 * page.uiScale
                    MetroButton { uiScale: page.uiScale; text: "Подтвердить"; onClicked: BluetoothControl.respondConfirmation(true) }
                    MetroButton { uiScale: page.uiScale; text: "Отмена"; onClicked: BluetoothControl.respondConfirmation(false) }
                }
            }
        }
        Text {
            visible: BluetoothControl.available && BluetoothControl.powered && BluetoothControl.devices.length === 0
            topPadding: 10 * page.uiScale
            text: BluetoothControl.discovering ? "Поиск устройств Bluetooth…" : "Нет устройств — нажмите «Поиск устройств»"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }

        Repeater {
            model: BluetoothControl.powered ? BluetoothControl.devices : []
            delegate: Rectangle {
                required property var modelData
                readonly property var entry: modelData
                width: body.width
                height: 54 * page.uiScale
                color: entry.connected ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.04)
                border.width: entry.connected ? 1 : 0
                border.color: Theme.accent
                Row {
                    anchors.fill: parent
                    anchors.leftMargin: 12 * page.uiScale
                    anchors.rightMargin: 8 * page.uiScale
                    spacing: 8 * page.uiScale
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - actBtn.width - (rmBtn.visible ? rmBtn.width + 8 * page.uiScale : 0) - 16 * page.uiScale)
                        spacing: 2 * page.uiScale
                        Text {
                            width: parent.width
                            text: entry.name
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: entry.connected ? Font.DemiBold : Font.Normal
                            font.pixelSize: 16 * page.uiScale
                            elide: Text.ElideRight
                        }
                        Text {
                            text: entry.connected ? "Подключено" : (entry.paired ? "Сопряжено" : "Доступно")
                            color: entry.connected ? Theme.accent : Theme.dim
                            font.family: Theme.font
                            font.pixelSize: 14 * page.uiScale
                        }
                    }
                    MetroButton {
                        id: actBtn
                        anchors.verticalCenter: parent.verticalCenter
                        uiScale: page.uiScale
                        text: entry.connected ? "Отключить" : (entry.paired ? "Подключить" : "Сопрячь")
                        onClicked: entry.connected ? BluetoothControl.disconnectDevice(entry.path)
                                                       : BluetoothControl.connectDevice(entry.path)
                    }
                    MetroButton {
                        id: rmBtn
                        anchors.verticalCenter: parent.verticalCenter
                        visible: entry.paired
                        uiScale: page.uiScale
                        text: "Удалить"
                        onClicked: BluetoothControl.removeDevice(entry.path)
                    }
                }
            }
        }
    }
}
