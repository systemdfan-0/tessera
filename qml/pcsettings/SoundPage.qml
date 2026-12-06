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
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Heading { uiScale: page.uiScale; text: "Устройства вывода" }
        SettingsCard {
            visible: !AudioMixer.available
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: "PipeWire (pw-dump / wpctl) недоступен — выбор устройств и громкость недоступны."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: AudioMixer.available && AudioMixer.sinks.length === 0
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: "Устройства вывода не найдены."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: AudioMixer.available && AudioMixer.sinks.length > 0
            uiScale: page.uiScale
            Repeater {
                model: AudioMixer.sinks
                delegate: Item {
                    id: sinkRow
                    required property var modelData
                    readonly property var entry: modelData
                    width: body.width
                    height: 108 * page.uiScale

                    Rectangle { visible: sinkRow.y > 0; width: parent.width; height: 1; color: Theme.line }
                    Rectangle {
                        anchors.fill: parent
                        color: sinkHover.containsMouse ? Theme.surfaceHover
                             : (sinkRow.entry.isDefault ? Theme.surfaceRaised : "transparent")
                    }
                    Rectangle {
                        visible: sinkRow.entry.isDefault
                        anchors.left: parent.left
                        width: 3 * page.uiScale
                        height: parent.height
                        color: Theme.accent
                    }
                    Column {
                        anchors.left: parent.left
                        anchors.leftMargin: 20 * page.uiScale
                        anchors.right: parent.right
                        anchors.rightMargin: 20 * page.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6 * page.uiScale
                        Row {
                            width: parent.width
                            spacing: 10 * page.uiScale
                            Text {
                                width: parent.width - sinkState.implicitWidth - sinkUse.width - 30 * page.uiScale
                                text: sinkRow.entry.description
                                color: Theme.fg
                                font.family: Theme.font
                                font.weight: sinkRow.entry.isDefault ? Font.Medium : Font.Normal
                                font.pixelSize: 15 * page.uiScale
                                elide: Text.ElideRight
                            }
                            Text {
                                id: sinkState
                                anchors.verticalCenter: parent.verticalCenter
                                text: sinkRow.entry.muted ? "Без звука" : Math.round(sinkRow.entry.volume * 100) + "%"
                                color: sinkRow.entry.isDefault ? Theme.accent : Theme.dim
                                font.family: Theme.font
                                font.pixelSize: 14 * page.uiScale
                            }
                            MetroButton {
                                id: sinkUse
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: page.uiScale
                                text: sinkRow.entry.isDefault ? "Выбрано" : "Выбрать"
                                onClicked: AudioMixer.setDefaultSink(sinkRow.entry.id)
                            }
                        }
                        Row {
                            width: parent.width
                            spacing: 8 * page.uiScale
                            Slider {
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: page.uiScale
                                width: parent.width - sinkMute.width - 8 * page.uiScale
                                value: sinkRow.entry.volume
                                onMoved: (v) => AudioMixer.setNodeVolume(sinkRow.entry.id, v)
                                Accessible.name: "Громкость: " + sinkRow.entry.description
                            }
                            MetroButton {
                                id: sinkMute
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: page.uiScale
                                text: sinkRow.entry.muted ? "Вкл." : "Выкл."
                                onClicked: AudioMixer.toggleNodeMute(sinkRow.entry.id)
                            }
                        }
                    }
                    MouseArea {
                        id: sinkHover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Устройства ввода" }
        SettingsCard {
            visible: AudioMixer.available && AudioMixer.sources.length === 0
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: "Микрофоны не найдены."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: AudioMixer.available && AudioMixer.sources.length > 0
            uiScale: page.uiScale
            Repeater {
                model: AudioMixer.sources
                delegate: Item {
                    id: sourceRow
                    required property var modelData
                    readonly property var entry: modelData
                    width: body.width
                    height: (sourceRow.entry.isDefault ? 108 : 66) * page.uiScale

                    Rectangle { visible: sourceRow.y > 0; width: parent.width; height: 1; color: Theme.line }
                    Rectangle {
                        anchors.fill: parent
                        color: sourceHover.containsMouse ? Theme.surfaceHover
                             : (sourceRow.entry.isDefault ? Theme.surfaceRaised : "transparent")
                    }
                    Rectangle {
                        visible: sourceRow.entry.isDefault
                        anchors.left: parent.left
                        width: 3 * page.uiScale
                        height: parent.height
                        color: Theme.accent
                    }
                    Column {
                        anchors.left: parent.left
                        anchors.leftMargin: 20 * page.uiScale
                        anchors.right: parent.right
                        anchors.rightMargin: 20 * page.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6 * page.uiScale
                        Row {
                            width: parent.width
                            spacing: 10 * page.uiScale
                            Text {
                                width: parent.width - sourceUse.width - sourceMute.width - 40 * page.uiScale
                                text: sourceRow.entry.description
                                color: Theme.fg
                                font.family: Theme.font
                                font.weight: sourceRow.entry.isDefault ? Font.Medium : Font.Normal
                                font.pixelSize: 15 * page.uiScale
                                elide: Text.ElideRight
                            }
                            MetroButton {
                                id: sourceUse
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: page.uiScale
                                text: sourceRow.entry.isDefault ? "Выбрано" : "Выбрать"
                                onClicked: AudioMixer.setDefaultSource(sourceRow.entry.id)
                            }
                            MetroButton {
                                id: sourceMute
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: page.uiScale
                                text: sourceRow.entry.muted ? "Вкл." : "Выкл."
                                onClicked: AudioMixer.toggleNodeMute(sourceRow.entry.id)
                            }
                        }
                        Slider {
                            uiScale: page.uiScale
                            visible: sourceRow.entry.isDefault
                            width: parent.width
                            value: sourceRow.entry.volume
                            onMoved: (v) => AudioMixer.setNodeVolume(sourceRow.entry.id, v)
                            Accessible.name: "Громкость микрофона: " + sourceRow.entry.description
                        }
                    }
                    MouseArea {
                        id: sourceHover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Громкость приложений" }
        SettingsCard {
            visible: AudioMixer.streams.length === 0
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: 68 * page.uiScale
                Text {
                    anchors.fill: parent
                    anchors.margins: 20 * page.uiScale
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: AudioMixer.available ? "Нет активных аудиопотоков." : "PipeWire (pw-dump / wpctl) недоступен."
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 14 * page.uiScale
                }
            }
        }
        SettingsCard {
            visible: AudioMixer.streams.length > 0
            uiScale: page.uiScale
            Repeater {
                model: AudioMixer.streams
                delegate: Item {
                    id: streamRow
                    required property var modelData
                    readonly property var entry: modelData
                    width: body.width
                    height: 100 * page.uiScale

                    Rectangle { visible: streamRow.y > 0; width: parent.width; height: 1; color: Theme.line }
                    Rectangle {
                        anchors.fill: parent
                        color: streamHover.containsMouse ? Theme.surfaceHover : "transparent"
                    }
                    Column {
                        anchors.left: parent.left
                        anchors.leftMargin: 20 * page.uiScale
                        anchors.right: parent.right
                        anchors.rightMargin: 20 * page.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6 * page.uiScale
                        Row {
                            width: parent.width
                            spacing: 8 * page.uiScale
                            Text {
                                width: parent.width - streamMute.width - 8 * page.uiScale
                                text: streamRow.entry.name + (streamRow.entry.mediaName ? " · " + streamRow.entry.mediaName : "")
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: 15 * page.uiScale
                                elide: Text.ElideRight
                            }
                            MetroButton {
                                id: streamMute
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: page.uiScale
                                text: streamRow.entry.muted ? "Вкл." : "Выкл."
                                onClicked: AudioMixer.toggleNodeMute(streamRow.entry.id)
                            }
                        }
                        Slider {
                            uiScale: page.uiScale
                            width: parent.width
                            value: streamRow.entry.volume
                            onMoved: (v) => AudioMixer.setNodeVolume(streamRow.entry.id, v)
                            Accessible.name: "Громкость приложения: " + streamRow.entry.name
                        }
                    }
                    MouseArea {
                        id: streamHover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }
                }
            }
        }

        Item {
            width: body.width
            height: 68 * page.uiScale
            MetroButton {
                anchors.top: parent.top
                anchors.topMargin: 20 * page.uiScale
                uiScale: page.uiScale
                text: "Обновить"
                onClicked: AudioMixer.refresh()
            }
        }
    }
}
