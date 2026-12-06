import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Сеть: Wi-Fi через NetworkManager, Ethernet и ввод пароля для защищённых сетей.
Flickable {
    id: page
    property real uiScale: 1
    property string expandedSsid: ""
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    Component.onCompleted: NetworkControl.refresh()

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Heading { uiScale: page.uiScale; text: "Беспроводная сеть" }
        SettingsCard {
            visible: !NetworkControl.available
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: "NetworkManager недоступен — управление сетью невозможно."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: NetworkControl.available
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Wi-Fi"
                description: NetworkControl.wifiEnabled
                    ? "Беспроводные сети включены"
                    : "Беспроводные сети выключены"
                Toggle {
                    uiScale: page.uiScale
                    checked: NetworkControl.wifiEnabled
                    onToggled: (v) => NetworkControl.setWifiEnabled(v)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Поиск сетей"
                description: NetworkControl.scanning ? "Идёт поиск…" : "Обновить список доступных сетей"
                Row {
                    spacing: 8 * page.uiScale
                    MetroButton {
                        uiScale: page.uiScale
                        text: NetworkControl.scanning ? "Поиск…" : "Обновить"
                        onClicked: NetworkControl.scan()
                    }
                    MetroButton {
                        uiScale: page.uiScale
                        visible: NetworkControl.activeSsid !== ""
                        text: "Отключиться"
                        onClicked: NetworkControl.disconnectWifi()
                    }
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Состояние"
                description: NetworkControl.activeSsid !== ""
                    ? "Подключено: " + NetworkControl.activeSsid
                    : (NetworkControl.ethernetConnected ? "Ethernet подключён"
                                                         : (NetworkControl.wifiEnabled ? "Сеть не выбрана" : "Wi-Fi выключен"))
            }
        }
        Text {
            visible: NetworkControl.lastError !== ""
            width: body.width
            topPadding: 10 * page.uiScale
            wrapMode: Text.WordWrap
            text: NetworkControl.lastError
            color: Theme.danger
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }

        Heading {
            visible: NetworkControl.available && NetworkControl.wifiEnabled
            uiScale: page.uiScale
            text: "Доступные сети"
        }

        SettingsCard {
            visible: NetworkControl.available && NetworkControl.wifiEnabled
                     && NetworkControl.accessPoints.length === 0
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: NetworkControl.scanning ? "Идёт поиск сетей…" : "Сети Wi-Fi не найдены."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: NetworkControl.available && NetworkControl.wifiEnabled
                     && NetworkControl.accessPoints.length > 0
            uiScale: page.uiScale
            Repeater {
                model: NetworkControl.wifiEnabled ? NetworkControl.accessPoints : []
                delegate: Item {
                    id: apRow
                    required property var modelData
                    readonly property var entry: modelData
                    readonly property bool expanded: page.expandedSsid === entry.ssid
                    width: body.width
                    height: 56 * page.uiScale + (apRow.expanded ? 94 * page.uiScale : 0)

                    Rectangle { visible: apRow.y > 0; width: parent.width; height: 1; color: Theme.line }
                    Rectangle {
                        width: parent.width
                        height: 56 * page.uiScale
                        color: apMa.containsMouse ? Theme.surfaceHover
                             : (apRow.entry.active ? Theme.surfaceRaised : "transparent")
                    }
                    Rectangle {
                        visible: apRow.entry.active
                        anchors.left: parent.left
                        width: 3 * page.uiScale
                        height: 56 * page.uiScale
                        color: Theme.accent
                    }
                    Row {
                        anchors.left: parent.left
                        anchors.leftMargin: 20 * page.uiScale
                        anchors.right: parent.right
                        anchors.rightMargin: 20 * page.uiScale
                        anchors.top: parent.top
                        height: 56 * page.uiScale
                        spacing: 10 * page.uiScale
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - apState.implicitWidth - 10 * page.uiScale
                            text: apRow.entry.ssid + (apRow.entry.secured ? " 🔒" : "")
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: apRow.entry.active ? Font.DemiBold : Font.Normal
                            font.pixelSize: 15 * page.uiScale
                            elide: Text.ElideRight
                        }
                        Text {
                            id: apState
                            anchors.verticalCenter: parent.verticalCenter
                            text: apRow.entry.active ? "Подключено" : (apRow.entry.strength + "%")
                            color: apRow.entry.active ? Theme.accent : Theme.dim
                            font.family: Theme.font
                            font.pixelSize: 14 * page.uiScale
                        }
                    }
                    MouseArea {
                        id: apMa
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        height: 56 * page.uiScale
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (apRow.entry.active) return
                            if (!apRow.entry.secured || apRow.entry.saved) {
                                page.expandedSsid = ""
                                NetworkControl.connectToNetwork(apRow.entry.ssid, apRow.entry.apPath, "",
                                                                apRow.entry.secured)
                            } else {
                                page.expandedSsid = apRow.expanded ? "" : apRow.entry.ssid
                            }
                        }
                    }

                    Rectangle {
                        visible: apRow.expanded
                        y: 56 * page.uiScale
                        width: parent.width
                        height: 94 * page.uiScale
                        color: Theme.well
                        Rectangle { width: parent.width; height: 1; color: Theme.line }
                        Rectangle {
                            x: 20 * page.uiScale
                            y: 12 * page.uiScale
                            width: parent.width - 40 * page.uiScale
                            height: 32 * page.uiScale
                            color: Theme.canvas
                            border.width: 1
                            border.color: Theme.accent
                            TextInput {
                                id: passField
                                anchors.fill: parent
                                anchors.leftMargin: 9 * page.uiScale
                                anchors.rightMargin: 9 * page.uiScale
                                verticalAlignment: TextInput.AlignVCenter
                                color: Theme.fg
                                clip: true
                                font.family: Theme.font
                                font.pixelSize: 15 * page.uiScale
                                echoMode: TextInput.Password
                                onAccepted: {
                                    NetworkControl.connectToNetwork(apRow.entry.ssid, apRow.entry.apPath, text, true)
                                    text = ""
                                    page.expandedSsid = ""
                                }
                                Accessible.name: "Пароль Wi-Fi: " + apRow.entry.ssid
                            }
                        }
                        Row {
                            x: 20 * page.uiScale
                            y: 54 * page.uiScale
                            spacing: 8 * page.uiScale
                            MetroButton {
                                uiScale: page.uiScale
                                text: "Подключить"
                                primary: true
                                onClicked: {
                                    NetworkControl.connectToNetwork(apRow.entry.ssid, apRow.entry.apPath,
                                                                    passField.text, true)
                                    passField.text = ""
                                    page.expandedSsid = ""
                                }
                            }
                            MetroButton {
                                uiScale: page.uiScale
                                text: "Отмена"
                                onClicked: { passField.text = ""; page.expandedSsid = "" }
                            }
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: apRow.entry.ssid
                }
            }
        }
    }
}
