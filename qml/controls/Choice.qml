import QtQuick
import Tessera
import Tessera.Core

// Выбор одного варианта из нескольких: ряд плашек (общий для всех экранов настроек)
Row {
    id: ch
    property real uiScale: 1
    property var options: []
    property string value
    signal picked(string id)
    spacing: 8 * ch.uiScale
    width: parent ? parent.width : 300
    Repeater {
        model: ch.options
        delegate: Rectangle {
            required property var modelData
            readonly property bool on: ch.value === modelData.id
            width: ch.options.length > 0 ? (ch.width - (ch.options.length - 1) * ch.spacing) / ch.options.length : 0
            height: 40 * ch.uiScale
            color: on ? Theme.accent : "transparent"
            border.width: on ? 0 : 1
            border.color: Theme.faint
            Text {
                anchors.centerIn: parent
                width: parent.width - 8 * ch.uiScale
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: modelData.name; color: Theme.fg
                font.family: Theme.font; font.pixelSize: 15 * ch.uiScale
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: ch.picked(modelData.id) }
            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.name
            Accessible.checked: on
        }
    }
}
