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
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Heading { uiScale: page.uiScale; text: "Адаптер" }
        SettingsCard {
            visible: !BluetoothControl.available
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: "Bluetooth недоступен — адаптер не найден или служба BlueZ не запущена."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: BluetoothControl.available
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Bluetooth"
                description: BluetoothControl.powered ? "Адаптер включён и готов к поиску" : "Адаптер выключен"
                Toggle {
                    uiScale: page.uiScale
                    checked: BluetoothControl.powered
                    onToggled: (v) => BluetoothControl.setPowered(v)
                }
            }
            SettingRow {
                visible: BluetoothControl.powered
                uiScale: page.uiScale
                title: "Поиск устройств"
                description: BluetoothControl.discovering ? "Идёт поиск ближайших устройств…" : "Найдите наушники, мышь или телефон"
                Row {
                    spacing: 8 * page.uiScale
                    MetroButton {
                        uiScale: page.uiScale
                        primary: !BluetoothControl.discovering
                        text: BluetoothControl.discovering ? "Остановить поиск" : "Поиск устройств"
                        onClicked: BluetoothControl.setDiscovering(!BluetoothControl.discovering)
                    }
                    MetroButton {
                        uiScale: page.uiScale
                        text: "Обновить"
                        onClicked: BluetoothControl.refresh()
                    }
                }
            }
        }

        Text {
            visible: BluetoothControl.lastError !== ""
            width: body.width
            topPadding: 10 * page.uiScale
            wrapMode: Text.WordWrap
            text: BluetoothControl.lastError
            color: Theme.danger
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }

        SettingsCard {
            visible: BluetoothControl.confirmPasskey !== ""
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: confirmColumn.height + 32 * page.uiScale
                Column {
                    id: confirmColumn
                    x: 20 * page.uiScale
                    y: 16 * page.uiScale
                    width: parent.width - 40 * page.uiScale
                    spacing: 10 * page.uiScale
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
                        MetroButton {
                            uiScale: page.uiScale
                            primary: true
                            text: "Подтвердить"
                            onClicked: BluetoothControl.respondConfirmation(true)
                        }
                        MetroButton {
                            uiScale: page.uiScale
                            text: "Отмена"
                            onClicked: BluetoothControl.respondConfirmation(false)
                        }
                    }
                }
            }
        }

        SettingsCard {
            visible: BluetoothControl.available && !BluetoothControl.powered
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: "Bluetooth выключен — включите адаптер, чтобы найти наушники, мышь или телефон."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }

        Heading {
            visible: BluetoothControl.available && BluetoothControl.powered
            uiScale: page.uiScale
            text: "Устройства"
        }
        SettingsCard {
            visible: BluetoothControl.available && BluetoothControl.powered
                     && BluetoothControl.devices.length === 0
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: BluetoothControl.discovering ? "Поиск устройств Bluetooth…"
                                                      : "Нет устройств — нажмите «Поиск устройств»."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: BluetoothControl.powered && BluetoothControl.devices.length > 0
            uiScale: page.uiScale
            Repeater {
                model: BluetoothControl.powered ? BluetoothControl.devices : []
                delegate: Item {
                    id: deviceRow
                    required property var modelData
                    readonly property var entry: modelData
                    width: body.width
                    height: 66 * page.uiScale

                    Rectangle { visible: deviceRow.y > 0; width: parent.width; height: 1; color: Theme.line }
                    Rectangle {
                        anchors.fill: parent
                        color: deviceHover.containsMouse ? Theme.surfaceHover
                             : (deviceRow.entry.connected ? Theme.surfaceRaised : "transparent")
                    }
                    Rectangle {
                        visible: deviceRow.entry.connected
                        anchors.left: parent.left
                        width: 3 * page.uiScale
                        height: parent.height
                        color: Theme.accent
                    }
                    Column {
                        anchors.left: parent.left
                        anchors.leftMargin: 20 * page.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - actions.width - 40 * page.uiScale)
                        spacing: 2 * page.uiScale
                        Text {
                            width: parent.width
                            text: deviceRow.entry.name
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: deviceRow.entry.connected ? Font.Medium : Font.Normal
                            font.pixelSize: 15 * page.uiScale
                            elide: Text.ElideRight
                        }
                        Text {
                            text: deviceRow.entry.connected ? "Подключено"
                                  : (deviceRow.entry.paired ? "Сопряжено" : "Доступно")
                            color: deviceRow.entry.connected ? Theme.accent : Theme.dim
                            font.family: Theme.font
                            font.pixelSize: 13 * page.uiScale
                        }
                    }
                    Row {
                        id: actions
                        anchors.right: parent.right
                        anchors.rightMargin: 20 * page.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8 * page.uiScale
                        MetroButton {
                            id: actBtn
                            uiScale: page.uiScale
                            text: deviceRow.entry.connected ? "Отключить"
                                  : (deviceRow.entry.paired ? "Подключить" : "Сопрячь")
                            onClicked: deviceRow.entry.connected
                                ? BluetoothControl.disconnectDevice(deviceRow.entry.path)
                                : BluetoothControl.connectDevice(deviceRow.entry.path)
                        }
                        MetroButton {
                            id: rmBtn
                            visible: deviceRow.entry.paired
                            uiScale: page.uiScale
                            text: "Удалить"
                            onClicked: BluetoothControl.removeDevice(deviceRow.entry.path)
                        }
                    }
                    MouseArea {
                        id: deviceHover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }
                }
            }
        }
    }
}
