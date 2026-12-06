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
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Wi-Fi" }
        Text {
            visible: !NetworkControl.available
            width: body.width
            wrapMode: Text.WordWrap
            text: "NetworkManager недоступен — управление сетью невозможно."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Row {
            visible: NetworkControl.available
            spacing: 8 * page.uiScale
            MetroButton {
                uiScale: page.uiScale
                text: NetworkControl.wifiEnabled ? "Выключить Wi-Fi" : "Включить Wi-Fi"
                onClicked: NetworkControl.setWifiEnabled(!NetworkControl.wifiEnabled)
            }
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
        Text {
            visible: NetworkControl.ethernetConnected
            topPadding: 8 * page.uiScale
            text: "Ethernet подключён"
            color: Theme.accent
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Text {
            visible: NetworkControl.activeSsid !== ""
            topPadding: 8 * page.uiScale
            text: "Подключено: " + NetworkControl.activeSsid
            color: Theme.fg
            font.family: Theme.font
            font.pixelSize: 16 * page.uiScale
        }
        Text {
            visible: NetworkControl.lastError !== ""
            width: body.width
            wrapMode: Text.WordWrap
            topPadding: 8 * page.uiScale
            text: NetworkControl.lastError
            color: "#FF9A9A"
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
        Text {
            visible: NetworkControl.available && NetworkControl.wifiEnabled && NetworkControl.accessPoints.length === 0
            topPadding: 10 * page.uiScale
            text: NetworkControl.scanning ? "Идёт поиск сетей…" : "Сети Wi-Fi не найдены"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }

        Repeater {
            model: NetworkControl.wifiEnabled ? NetworkControl.accessPoints : []
            delegate: Column {
                required property var modelData
                readonly property var entry: modelData
                readonly property bool expanded: page.expandedSsid === entry.ssid
                width: body.width
                spacing: 4 * page.uiScale

                Rectangle {
                    width: parent.width
                    height: 46 * page.uiScale
                    color: entry.active ? Qt.rgba(1, 1, 1, 0.12) : (apMa.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.04))
                    border.width: entry.active ? 1 : 0
                    border.color: Theme.accent
                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 12 * page.uiScale
                        anchors.rightMargin: 12 * page.uiScale
                        spacing: 8 * page.uiScale
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - stateText.width - 8 * page.uiScale
                            text: entry.ssid + (entry.secured ? " 🔒" : "")
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: entry.active ? Font.DemiBold : Font.Normal
                            font.pixelSize: 16 * page.uiScale
                            elide: Text.ElideRight
                        }
                        Text {
                            id: stateText
                            anchors.verticalCenter: parent.verticalCenter
                            text: entry.active ? "Подключено" : (entry.strength + "%")
                            color: entry.active ? Theme.accent : Theme.dim
                            font.family: Theme.font
                            font.pixelSize: 14 * page.uiScale
                        }
                    }
                    MouseArea {
                        id: apMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (entry.active) return
                            if (!entry.secured || entry.saved) {
                                page.expandedSsid = ""
                                NetworkControl.connectToNetwork(entry.ssid, entry.apPath, "", entry.secured)
                            } else {
                                page.expandedSsid = expanded ? "" : entry.ssid
                            }
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: entry.ssid
                }

                Rectangle {
                    visible: expanded
                    width: parent.width
                    height: 82 * page.uiScale
                    color: Theme.surfaceRaised
                    border.width: 1
                    border.color: Theme.line
                    Column {
                        anchors.fill: parent
                        anchors.margins: 10 * page.uiScale
                        spacing: 6 * page.uiScale
                        Rectangle {
                            width: parent.width
                            height: 30 * page.uiScale
                            color: Theme.well
                            border.width: 1
                            border.color: Theme.accent
                            TextInput {
                                id: passField
                                anchors.fill: parent
                                anchors.margins: 5 * page.uiScale
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: 15 * page.uiScale
                                echoMode: TextInput.Password
                                onAccepted: {
                                    NetworkControl.connectToNetwork(entry.ssid, entry.apPath, text, true)
                                    text = ""
                                    page.expandedSsid = ""
                                }
                                Accessible.name: "Пароль Wi-Fi: " + entry.ssid
                            }
                        }
                        Row {
                            spacing: 8 * page.uiScale
                            MetroButton {
                                uiScale: page.uiScale
                                text: "Подключить"
                                onClicked: {
                                    NetworkControl.connectToNetwork(entry.ssid, entry.apPath, passField.text, true)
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
                }
            }
        }
    }
}
