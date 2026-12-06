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

    // Одна строка звука для устройства вывода, микрофона или приложения:
    // сверху название и «По умолчанию» / «Сделать основным», снизу
    // переключатель звука, ползунок громкости и процент.
    component AudioRow: Item {
        id: row
        property var entry: ({})
        property string kind: "sink"
        readonly property bool isDevice: kind !== "stream"
        readonly property bool current: isDevice && !!entry.isDefault
        readonly property string label: kind === "stream"
            ? entry.name + (entry.mediaName ? " · " + entry.mediaName : "")
            : entry.description
        width: body.width
        height: 92 * page.uiScale

        Rectangle { visible: row.y > 0; width: parent.width; height: 1; color: Theme.line }
        Rectangle {
            anchors.fill: parent; anchors.topMargin: row.y > 0 ? 1 : 0
            color: hover.containsMouse ? Theme.surfaceHover : (row.current ? Theme.surfaceRaised : "transparent")
        }
        Rectangle { visible: row.current; width: 3 * page.uiScale; height: parent.height; color: Theme.accent }
        MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }

        Text {
            anchors.left: parent.left; anchors.leftMargin: 20 * page.uiScale
            anchors.right: side.left; anchors.rightMargin: 16 * page.uiScale
            y: 16 * page.uiScale
            text: row.label
            color: Theme.fg
            font.family: Theme.font; font.weight: row.current ? Font.Medium : Font.Normal
            font.pixelSize: 15 * page.uiScale
            elide: Text.ElideRight
        }
        Item {
            id: side
            anchors.right: parent.right; anchors.rightMargin: 20 * page.uiScale
            y: 10 * page.uiScale
            width: row.isDevice ? (row.current ? currentText.implicitWidth : useBtn.width) : 0
            height: 32 * page.uiScale
            Text {
                id: currentText
                visible: row.current
                anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                text: "По умолчанию"
                color: Theme.accent
                font.family: Theme.font; font.pixelSize: 13 * page.uiScale
            }
            MetroButton {
                id: useBtn
                visible: row.isDevice && !row.current
                anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                uiScale: page.uiScale
                text: "Сделать основным"
                onClicked: row.kind === "sink" ? AudioMixer.setDefaultSink(row.entry.id)
                                               : AudioMixer.setDefaultSource(row.entry.id)
            }
        }
        Row {
            anchors.left: parent.left; anchors.leftMargin: 20 * page.uiScale
            anchors.right: parent.right; anchors.rightMargin: 20 * page.uiScale
            anchors.bottom: parent.bottom; anchors.bottomMargin: 16 * page.uiScale
            spacing: 16 * page.uiScale
            Toggle {
                id: muteToggle
                anchors.verticalCenter: parent.verticalCenter
                uiScale: page.uiScale
                checked: !row.entry.muted
                onToggled: AudioMixer.toggleNodeMute(row.entry.id)
                Accessible.name: (row.entry.muted ? "Включить звук: " : "Выключить звук: ") + row.label
            }
            Slider {
                anchors.verticalCenter: parent.verticalCenter
                uiScale: page.uiScale
                width: parent.width - muteToggle.width - pct.width - 2 * parent.spacing
                opacity: row.entry.muted ? 0.45 : 1
                value: row.entry.volume
                onMoved: (v) => AudioMixer.setNodeVolume(row.entry.id, v)
                Accessible.name: "Громкость: " + row.label
            }
            Text {
                id: pct
                anchors.verticalCenter: parent.verticalCenter
                width: 64 * page.uiScale
                horizontalAlignment: Text.AlignRight
                text: row.entry.muted ? "Без звука" : Math.round(row.entry.volume * 100) + "%"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 14 * page.uiScale
            }
        }
    }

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
                delegate: AudioRow { required property var modelData; entry: modelData; kind: "sink" }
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
                delegate: AudioRow { required property var modelData; entry: modelData; kind: "source" }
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
                delegate: AudioRow { required property var modelData; entry: modelData; kind: "stream" }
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
