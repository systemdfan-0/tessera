import QtQuick
import Tessera
import Tessera.Core

// Плитка-помидор: нажатие запускает и ставит на паузу; кольцо показывает, сколько прошло
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    readonly property bool small: tile.size === "small"
    clip: true

    Canvas {
        id: ring
        anchors.centerIn: parent
        anchors.verticalCenterOffset: t.small ? 0 : -6 * t.uiScale
        width: Math.min(parent.width, parent.height) * (t.small ? 0.8 : 0.66); height: width
        property real p: Pomodoro.progress
        onPChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"), lw = Math.max(3, width * 0.05)
            c.reset()
            c.lineWidth = lw
            c.strokeStyle = Qt.rgba(1, 1, 1, 0.22)
            c.beginPath(); c.arc(width / 2, height / 2, width / 2 - lw, 0, Math.PI * 2); c.stroke()
            c.strokeStyle = "#FFFFFF"
            c.beginPath(); c.arc(width / 2, height / 2, width / 2 - lw, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * p); c.stroke()
        }
    }
    Text {
        anchors.centerIn: ring
        text: { Pomodoro.left; return Pomodoro.text() }
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.Light; font.pixelSize: ring.width * (t.small ? 0.3 : 0.24)
    }
    Text {
        visible: !t.small
        anchors.horizontalCenter: ring.horizontalCenter
        anchors.top: ring.verticalCenter; anchors.topMargin: ring.width * 0.17
        text: !Pomodoro.running && Pomodoro.left === Pomodoro.total ? "Старт"
            : !Pomodoro.running ? "Пауза"
            : Pomodoro.phase === "work" ? (Pomodoro.done % 4 + 1) + " из 4" : "Перерыв"
        color: Theme.dim
        font.family: Theme.font; font.pixelSize: 13 * t.uiScale
    }
    Text {
        visible: !t.small
        x: 9 * t.uiScale
        anchors.bottom: parent.bottom; anchors.bottomMargin: 7 * t.uiScale
        text: "Помидор"
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 14 * t.uiScale
    }
}
