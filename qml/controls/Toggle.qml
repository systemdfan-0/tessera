import QtQuick
import Tessera
import Tessera.Core

// Переключатель Metro: прямоугольник с бегунком (общий для всех экранов настроек)
Item {
    id: tg
    property real uiScale: 1
    property string text
    property bool checked
    signal toggled(bool v)
    width: parent ? parent.width : 300
    height: 56 * tg.uiScale
    Text {
        anchors.left: parent.left
        anchors.right: sw.left
        anchors.rightMargin: 12 * tg.uiScale
        anchors.verticalCenter: parent.verticalCenter
        text: tg.text
        wrapMode: Text.WordWrap
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 17 * tg.uiScale
    }
    Rectangle {
        id: sw
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 50 * tg.uiScale; height: 20 * tg.uiScale
        color: "transparent"
        border.width: 2 * tg.uiScale
        border.color: Theme.fg
        Rectangle {
            x: 4 * tg.uiScale; y: 4 * tg.uiScale
            height: parent.height - 8 * tg.uiScale
            width: tg.checked ? parent.width - 8 * tg.uiScale - 12 * tg.uiScale : 0
            color: Theme.accent
            Behavior on width { NumberAnimation { duration: 160 } }
        }
        Rectangle {
            width: 12 * tg.uiScale; height: 26 * tg.uiScale
            anchors.verticalCenter: parent.verticalCenter
            x: tg.checked ? parent.width - width : 0
            color: Theme.fg
            Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tg.toggled(!tg.checked) }
    Accessible.role: Accessible.CheckBox
    Accessible.name: tg.text
    Accessible.checked: tg.checked
}
