import QtQuick
import Tessera
import Tessera.Core

// Переключатель «Плитка и край»: прямоугольная рамка с квадратным бегунком.
// С text — строка настройки (подпись слева, переключатель справа),
// без text — только сам переключатель (например, внутри SettingRow).
Item {
    id: tg
    property real uiScale: 1
    property string text
    property string description
    property bool checked
    signal toggled(bool v)

    readonly property bool bare: text === ""
    width: bare ? sw.width : (parent ? parent.width : 300)
    height: bare ? sw.height : Math.max(56 * uiScale, label.implicitHeight + 20 * uiScale)
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled
    Keys.onSpacePressed: tg.toggled(!tg.checked)
    Keys.onReturnPressed: tg.toggled(!tg.checked)

    Column {
        id: label
        visible: !tg.bare
        anchors.left: parent.left
        anchors.right: sw.left
        anchors.rightMargin: 16 * tg.uiScale
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2 * tg.uiScale
        Text {
            width: parent.width
            text: tg.text
            wrapMode: Text.WordWrap
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 15 * tg.uiScale
        }
        Text {
            visible: tg.description !== ""
            width: parent.width
            text: tg.description
            wrapMode: Text.WordWrap
            color: Theme.dim
            font.family: Theme.font; font.pixelSize: 13 * tg.uiScale
        }
    }

    Rectangle {
        id: sw
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 44 * tg.uiScale; height: 22 * tg.uiScale
        color: tg.checked ? Theme.accent : (ma.containsMouse ? Theme.surfaceHover : "transparent")
        border.width: 2 * tg.uiScale
        border.color: tg.checked ? Theme.accent : Theme.fg
        Behavior on color { ColorAnimation { duration: Theme.motionFast } }
        Rectangle {
            width: 12 * tg.uiScale; height: width
            anchors.verticalCenter: parent.verticalCenter
            x: tg.checked ? parent.width - width - 5 * tg.uiScale : 5 * tg.uiScale
            color: Theme.fg
            Behavior on x { NumberAnimation { duration: Theme.motionFast; easing.type: Easing.OutCubic } }
        }
        // фокус с клавиатуры
        Rectangle {
            visible: tg.activeFocus
            anchors.fill: parent; anchors.margins: -4 * tg.uiScale
            color: "transparent"; border.width: 1; border.color: Theme.fg
        }
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        enabled: tg.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: tg.toggled(!tg.checked)
    }
    Accessible.role: Accessible.CheckBox
    Accessible.name: tg.text
    Accessible.checked: tg.checked
}
