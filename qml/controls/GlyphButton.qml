import QtQuick
import Tessera
import Tessera.Core

// Маленькая квадратная кнопка со знаком: закрыть, назад, стрелки календаря,
// закрепить/удалить запись. active — включённое состояние (например, закреплено).
Item {
    id: gb
    property real uiScale: 1
    property string glyph
    property string accessibleName: glyph
    property real size: Math.round(30 * uiScale)
    property bool active: false
    property bool outlined: false
    property bool focusable: true
    signal clicked()

    width: size
    height: size
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: focusable && enabled
    Keys.onReturnPressed: if (enabled) gb.clicked()
    Keys.onEnterPressed: if (enabled) gb.clicked()
    Keys.onSpacePressed: if (enabled) gb.clicked()

    Rectangle {
        anchors.fill: parent
        color: gb.active ? Theme.accent : (ma.containsMouse ? Theme.surfaceHover : "transparent")
        border.width: gb.outlined && !gb.active ? 1 : 0
        border.color: Theme.lineStrong
    }
    Text {
        anchors.centerIn: parent
        text: gb.glyph
        color: Theme.fg
        font.family: Theme.font
        font.pixelSize: Math.round(15 * gb.uiScale)
    }
    Rectangle {
        visible: gb.activeFocus
        anchors.fill: parent
        anchors.margins: -2 * gb.uiScale
        color: "transparent"
        border.width: 1
        border.color: Theme.fg
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        enabled: gb.enabled
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: gb.clicked()
    }
    Accessible.role: Accessible.Button
    Accessible.name: gb.accessibleName
}
