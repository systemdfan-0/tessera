import QtQuick
import Tessera
import Tessera.Core

// Ползунок Metro: тонкая полоса и прямоугольный бегунок (общий для всех экранов настроек)
Item {
    id: sl
    property real uiScale: 1
    property real value: 0.5
    signal moved(real v)
    width: parent ? parent.width : 300
    height: 36 * sl.uiScale
    Rectangle { id: track; anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 6 * sl.uiScale; color: Theme.faint }
    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: sl.value * parent.width; height: 6 * sl.uiScale; color: Theme.accent }
    Rectangle {
        x: sl.value * (parent.width - width)
        anchors.verticalCenter: parent.verticalCenter
        width: 12 * sl.uiScale; height: 26 * sl.uiScale; color: Theme.fg
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        function at(x) { sl.moved(Math.round(Math.max(0, Math.min(1, x / width)) * 20) / 20) }
        onPressed: (m) => at(m.x)
        onPositionChanged: (m) => { if (pressed) at(m.x) }
    }
    Accessible.role: Accessible.Slider
    Accessible.name: "Ползунок"
    Accessible.value: sl.value
}
