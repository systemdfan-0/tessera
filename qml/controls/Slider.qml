import QtQuick
import Tessera
import Tessera.Core

// Ползунок: тонкая полоса, заполнение акцентом, прямоугольный бегунок.
// maxVal позволяет выйти за 100 % (усиление звука), muted приглушает заливку.
Item {
    id: sl
    property real uiScale: 1
    property real value: 0.5
    property real maxVal: 1.0
    property real step: 0.05
    property bool muted: false
    signal moved(real v)
    width: parent ? parent.width : 300
    height: 28 * sl.uiScale
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled

    readonly property real ratio: Math.max(0, Math.min(1, sl.value / Math.max(0.0001, sl.maxVal)))

    function quantize(v) {
        const q = Math.round(v / sl.step) * sl.step
        return Math.max(0, Math.min(sl.maxVal, Math.round(q * 10000) / 10000))
    }
    Keys.onLeftPressed: sl.moved(sl.quantize(sl.value - sl.step))
    Keys.onRightPressed: sl.moved(sl.quantize(sl.value + sl.step))

    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 2 * sl.uiScale; color: Theme.lineStrong }
    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: sl.ratio * parent.width; height: 2 * sl.uiScale; color: sl.muted ? Theme.dim : Theme.accent }
    Rectangle {
        id: knob
        x: sl.ratio * (parent.width - width)
        anchors.verticalCenter: parent.verticalCenter
        width: 10 * sl.uiScale; height: 22 * sl.uiScale
        color: Theme.fg
        opacity: ma.pressed || ma.containsMouse || sl.activeFocus ? 1 : 0.88
        border.width: sl.activeFocus ? 2 : 0
        border.color: Theme.accent
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        function at(x) { sl.moved(sl.quantize(Math.max(0, Math.min(1, x / width)) * sl.maxVal)) }
        onPressed: (m) => at(m.x)
        onPositionChanged: (m) => { if (pressed) at(m.x) }
    }
    Accessible.role: Accessible.Slider
    Accessible.name: "Ползунок"
}
