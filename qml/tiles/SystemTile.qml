import QtQuick
import Tessera
import Tessera.Core

// Живая плитка «Система»: загрузка процессора с графиком и память
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    readonly property bool wide: tile.size === "wide"
    property var hist: []
    clip: true

    Connections {
        target: Sys
        function onUpdated() {
            const h = t.hist.slice(-39)
            h.push(Sys.cpu)
            t.hist = h
            graph.requestPaint()
        }
    }

    Canvas {
        id: graph
        visible: t.wide
        anchors.fill: parent
        onPaint: {
            const c = getContext("2d")
            c.reset()
            const n = t.hist.length
            if (n < 2) return
            const step = width / 39
            c.beginPath()
            c.moveTo(width - (n - 1) * step, height)
            for (let i = 0; i < n; i++) c.lineTo(width - (n - 1 - i) * step, height - t.hist[i] * height * 0.8)
            c.lineTo(width, height)
            c.closePath()
            c.fillStyle = Qt.rgba(1, 1, 1, 0.14)
            c.fill()
        }
    }
    Text {
        id: cpuText
        x: 12 * t.uiScale; y: 6 * t.uiScale
        text: Math.round(Sys.cpu * 100) + "%"
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.Light; font.pixelSize: (t.wide ? 54 : 44) * t.uiScale
    }
    // Без подписи крупный процент читается как память (рядом полоска «Память»)
    Text {
        anchors.left: cpuText.right; anchors.leftMargin: 6 * t.uiScale
        anchors.baseline: cpuText.baseline
        text: "ЦП"
        color: Theme.dim
        font.family: Theme.font; font.pixelSize: 14 * t.uiScale
    }
    Column {
        x: 14 * t.uiScale
        y: (t.wide ? 70 : 60) * t.uiScale
        width: (t.wide ? t.width / 2 : t.width) - 28 * t.uiScale
        spacing: 5 * t.uiScale
        Text { text: "Память"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 14 * t.uiScale }
        Rectangle {
            width: parent.width; height: 4 * t.uiScale; color: Qt.rgba(1, 1, 1, 0.2)
            Rectangle { width: parent.width * Sys.mem; height: parent.height; color: Theme.fg; Behavior on width { NumberAnimation { duration: 600 } } }
        }
        Text { text: Sys.memText; color: Theme.dim; font.family: Theme.font; font.pixelSize: 14 * t.uiScale; visible: t.wide || t.height > 140 * t.uiScale }
    }
    Text {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        text: t.wide ? "Система · работает " + Sys.uptimeText : "Система"
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 15 * t.uiScale
    }
}
