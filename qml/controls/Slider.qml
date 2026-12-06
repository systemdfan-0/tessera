import QtQuick
import Tessera
import Tessera.Core

// Ползунок: тонкая полоса, заполнение акцентом, прямоугольный бегунок.
Item {
    id: sl
    property real uiScale: 1
    property real value: 0.5
    property real step: 0.05
    signal moved(real v)
    width: parent ? parent.width : 300
    height: 28 * sl.uiScale
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled
    Keys.onLeftPressed: sl.moved(Math.max(0, Math.round((sl.value - sl.step) * 100) / 100))
    Keys.onRightPressed: sl.moved(Math.min(1, Math.round((sl.value + sl.step) * 100) / 100))

    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 2 * sl.uiScale; color: Theme.lineStrong }
    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: sl.value * parent.width; height: 2 * sl.uiScale; color: Theme.accent }
    Rectangle {
        id: knob
        x: sl.value * (parent.width - width)
        anchors.verticalCenter: parent.verticalCenter
        width: 10 * sl.uiScale; height: 22 * sl.uiScale
        color: ma.pressed || ma.containsMouse || sl.activeFocus ? Theme.fg : Qt.rgba(1, 1, 1, 0.88)
        border.width: sl.activeFocus ? 2 : 0
        border.color: Theme.accent
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        function at(x) { sl.moved(Math.round(Math.max(0, Math.min(1, x / width)) / sl.step) * sl.step) }
        onPressed: (m) => at(m.x)
        onPositionChanged: (m) => { if (pressed) at(m.x) }
    }
    Accessible.role: Accessible.Slider
    Accessible.name: "Ползунок"
}
