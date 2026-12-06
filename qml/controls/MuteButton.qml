import QtQuick
import Tessera
import Tessera.Core

// Кнопка-глиф динамика: выключает и включает звук. Волны гаснут вместе с mute.
Item {
    id: mb
    property real uiScale: 1
    property bool muted: false
    property real volume: 0
    property string accessibleName: mb.muted ? "Включить звук" : "Выключить звук"
    signal clicked()

    width: Math.round(30 * uiScale)
    height: width
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled
    Keys.onReturnPressed: if (enabled) mb.clicked()
    Keys.onEnterPressed: if (enabled) mb.clicked()
    Keys.onSpacePressed: if (enabled) mb.clicked()

    Rectangle {
        anchors.fill: parent
        color: ma.containsMouse ? Theme.surfaceHover : "transparent"
    }
    Canvas {
        id: icon
        anchors.fill: parent
        anchors.margins: 5 * mb.uiScale
        onPaint: {
            const c = getContext("2d"), s = width
            c.reset()
            c.fillStyle = mb.muted ? Theme.muted : Theme.fg
            c.strokeStyle = mb.muted ? Theme.muted : Theme.fg
            c.lineWidth = Math.max(1.2, s * 0.11)
            c.beginPath()
            c.moveTo(s * 0.10, s * 0.36)
            c.lineTo(s * 0.32, s * 0.36)
            c.lineTo(s * 0.54, s * 0.18)
            c.lineTo(s * 0.54, s * 0.82)
            c.lineTo(s * 0.32, s * 0.64)
            c.lineTo(s * 0.10, s * 0.64)
            c.closePath()
            c.fill()
            if (mb.muted || mb.volume <= 0.01) {
                c.beginPath()
                c.moveTo(s * 0.68, s * 0.34); c.lineTo(s * 0.90, s * 0.66)
                c.moveTo(s * 0.90, s * 0.34); c.lineTo(s * 0.68, s * 0.66)
                c.stroke()
            } else {
                c.beginPath(); c.arc(s * 0.54, s * 0.5, s * 0.22, -0.7, 0.7); c.stroke()
                if (mb.volume > 0.45) {
                    c.beginPath(); c.arc(s * 0.54, s * 0.5, s * 0.38, -0.7, 0.7); c.stroke()
                }
            }
        }
    }
    Rectangle {
        visible: mb.activeFocus
        anchors.fill: parent
        anchors.margins: -2 * mb.uiScale
        color: "transparent"
        border.width: 1
        border.color: Theme.fg
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        enabled: mb.enabled
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: mb.clicked()
    }
    onMutedChanged: icon.requestPaint()
    onVolumeChanged: icon.requestPaint()
    Component.onCompleted: icon.requestPaint()
    Accessible.role: Accessible.Button
    Accessible.name: mb.accessibleName
}
