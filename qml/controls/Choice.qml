import QtQuick
import Tessera
import Tessera.Core

// Сегменты: варианты стоят вплотную, выбранный залит акцентом.
// compact: true — ширина по содержимому (для правой части SettingRow),
// иначе ряд растягивается на всю ширину родителя.
Row {
    id: ch
    property real uiScale: 1
    property var options: []
    property string value
    property bool compact: false
    signal picked(string id)
    spacing: -1
    width: compact ? implicitWidth : (parent ? parent.width : 300)
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled

    function indexOfValue() {
        for (let i = 0; i < options.length; ++i) if (options[i].id === value) return i
        return -1
    }
    Keys.onLeftPressed: { const i = indexOfValue(); if (i > 0) picked(options[i - 1].id) }
    Keys.onRightPressed: { const i = indexOfValue(); if (i < options.length - 1) picked(options[i + 1].id) }

    Repeater {
        model: ch.options
        delegate: Rectangle {
            required property var modelData
            required property int index
            readonly property bool on: ch.value === modelData.id
            width: ch.compact
                ? seg.implicitWidth + 28 * ch.uiScale
                : (ch.options.length > 0 ? (ch.width + (ch.options.length - 1)) / ch.options.length : 0)
            height: 36 * ch.uiScale
            z: on ? 2 : (ma.containsMouse ? 1 : 0)
            color: on ? Theme.accent : (ma.containsMouse ? Theme.surfaceHover : "transparent")
            border.width: 1
            border.color: on ? Theme.accent : (ch.activeFocus ? Theme.fg : Theme.lineStrong)
            Text {
                id: seg
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width - 8 * ch.uiScale)
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: modelData.name
                color: on ? Theme.fg : Theme.dim
                font.family: Theme.font; font.pixelSize: 14 * ch.uiScale
                font.weight: on ? Font.Medium : Font.Normal
            }
            MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: ch.picked(modelData.id) }
            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.name
            Accessible.checked: on
        }
    }
}
