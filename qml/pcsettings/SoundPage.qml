import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Звук: устройства вывода и ввода через PipeWire и громкость приложений.
Flickable {
    id: page
    property real uiScale: 1
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    Component.onCompleted: AudioMixer.refresh()

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Устройства вывода" }
        Text {
            visible: !AudioMixer.available
            width: body.width
            wrapMode: Text.WordWrap
            text: "PipeWire (pw-dump / wpctl) недоступен — выбор устройств недоступен."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Repeater {
            model: AudioMixer.sinks
            delegate: Column {
                required property var modelData
                readonly property var entry: modelData
                width: body.width
                spacing: 4 * page.uiScale
                Rectangle {
                    width: parent.width
                    height: 44 * page.uiScale
                    color: entry.isDefault ? Qt.rgba(1, 1, 1, 0.12) : (sinkMa.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(1, 1, 1, 0.04))
                    border.width: entry.isDefault ? 1 : 0
                    border.color: Theme.accent
                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 12 * page.uiScale
                        anchors.rightMargin: 8 * page.uiScale
                        spacing: 8 * page.uiScale
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - useBtn.width - volumeText.width - 24 * page.uiScale
                            text: entry.description
                            color: Theme.fg
                            font.family: Theme.font
                            font.pixelSize: 16 * page.uiScale
                            elide: Text.ElideRight
                        }
                        Text {
                            id: volumeText
                            anchors.verticalCenter: parent.verticalCenter
                            text: entry.muted ? "Без звука" : Math.round(entry.volume * 100) + "%"
                            color: Theme.dim
                            font.family: Theme.font
                            font.pixelSize: 14 * page.uiScale
                        }
                        MetroButton {
                            id: useBtn
                            anchors.verticalCenter: parent.verticalCenter
                            uiScale: page.uiScale
                            text: entry.isDefault ? "Выбрано" : "Выбрать"
                            onClicked: AudioMixer.setDefaultSink(entry.id)
                        }
                    }
                    MouseArea {
                        id: sinkMa
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }
                }
                Row {
                    width: parent.width
                    spacing: 8 * page.uiScale
                    Slider {
                        uiScale: page.uiScale
                        width: parent.width - muteBtn.width - 8 * page.uiScale
                        value: entry.volume
                        onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                        Accessible.name: "Громкость: " + entry.description
                    }
                    MetroButton {
                        id: muteBtn
                        uiScale: page.uiScale
                        text: entry.muted ? "Вкл." : "Выкл."
                        onClicked: AudioMixer.toggleNodeMute(entry.id)
                    }
                }
            }
        }

        Heading { text: "Устройства ввода" }
        Text {
            visible: AudioMixer.sources.length === 0
            text: "Микрофоны не найдены"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Repeater {
            model: AudioMixer.sources
            delegate: Column {
                required property var modelData
                readonly property var entry: modelData
                width: body.width
                spacing: 4 * page.uiScale
                Rectangle {
                    width: parent.width
                    height: 44 * page.uiScale
                    color: entry.isDefault ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.04)
                    border.width: entry.isDefault ? 1 : 0
                    border.color: Theme.accent
                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 12 * page.uiScale
                        anchors.rightMargin: 8 * page.uiScale
                        spacing: 8 * page.uiScale
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - srcBtn.width - srcMute.width - 24 * page.uiScale
                            text: entry.description
                            color: Theme.fg
                            font.family: Theme.font
                            font.pixelSize: 16 * page.uiScale
                            elide: Text.ElideRight
                        }
                        MetroButton {
                            id: srcBtn
                            anchors.verticalCenter: parent.verticalCenter
                            uiScale: page.uiScale
                            text: entry.isDefault ? "Выбрано" : "Выбрать"
                            onClicked: AudioMixer.setDefaultSource(entry.id)
                        }
                        MetroButton {
                            id: srcMute
                            anchors.verticalCenter: parent.verticalCenter
                            uiScale: page.uiScale
                            text: entry.muted ? "Вкл." : "Выкл."
                            onClicked: AudioMixer.toggleNodeMute(entry.id)
                        }
                    }
                }
                Slider {
                    uiScale: page.uiScale
                    visible: entry.isDefault
                    value: entry.volume
                    onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                    Accessible.name: "Громкость микрофона: " + entry.description
                }
            }
        }

        Heading { text: "Громкость приложений" }
        Text {
            visible: AudioMixer.streams.length === 0
            text: AudioMixer.available ? "Нет активных аудиопотоков" : "PipeWire (pw-dump / wpctl) недоступен"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Repeater {
            model: AudioMixer.streams
            delegate: Column {
                required property var modelData
                readonly property var entry: modelData
                width: body.width
                spacing: 4 * page.uiScale
                Row {
                    width: parent.width
                    spacing: 8 * page.uiScale
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - streamMute.width - 8 * page.uiScale
                        text: entry.name + (entry.mediaName ? " · " + entry.mediaName : "")
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: 15 * page.uiScale
                        elide: Text.ElideRight
                    }
                    MetroButton {
                        id: streamMute
                        uiScale: page.uiScale
                        text: entry.muted ? "Вкл." : "Выкл."
                        onClicked: AudioMixer.toggleNodeMute(entry.id)
                    }
                }
                Slider {
                    uiScale: page.uiScale
                    value: entry.volume
                    onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                    Accessible.name: "Громкость приложения: " + entry.name
                }
            }
        }

        Row {
            topPadding: 18 * page.uiScale
            spacing: 8 * page.uiScale
            MetroButton { uiScale: page.uiScale; text: "Обновить"; onClicked: AudioMixer.refresh() }
        }
    }
}
