import QtQuick

// Снежная «шапка» на верхнем крае плитки: медленно нарастает, осыпается при наклоне или запуске.
Item {
    id: cap
    property bool active: false
    property real uiScale: 1
    property real amount: 0              // 0..1 — сколько снега лежит
    readonly property real maxH: 9 * uiScale
    property real seed: Math.random() * 1000

    height: maxH
    y: -maxH + 1
    visible: active && (amount > 0.01 || fall.running)

    // Нарастание: от пустой до полной шапки за 40–80 секунд
    NumberAnimation on amount {
        id: grow
        running: cap.active && cap.amount < 1 && !fall.running
        to: 1
        duration: (1 - cap.amount) * (40000 + (cap.seed % 40) * 1000)
    }
    // При запуске немного снега уже лежит
    function settle() { amount = active ? 0.25 + (seed % 30) / 100 : 0 }
    onActiveChanged: settle()
    Component.onCompleted: settle()

    function shake() {
        if (!active || amount < 0.08) return
        crumbs.level = amount
        amount = 0
        fall.restart()
    }

    Canvas {
        id: shape
        anchors.fill: parent
        anchors.leftMargin: -2 * cap.uiScale
        anchors.rightMargin: -2 * cap.uiScale
        transform: Scale { origin.y: shape.height; yScale: cap.amount }
        onWidthChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"), w = width, h = height, s = cap.seed
            c.reset()
            c.beginPath()
            c.moveTo(0, h)
            // неровный верх: сумма синусов, скруглённые края
            const n = Math.max(8, Math.round(w / 6))
            for (let i = 0; i <= n; i++) {
                const t = i / n, x = t * w
                const edge = Math.min(1, Math.min(t, 1 - t) * 10)
                const bump = 0.55 + 0.25 * Math.sin(t * 13 + s) + 0.15 * Math.sin(t * 31 + s * 2) + 0.05 * Math.sin(t * 71 + s * 3)
                c.lineTo(x, h - h * Math.max(0.1, bump) * Math.sqrt(edge))
            }
            c.lineTo(w, h)
            c.closePath()
            const g = c.createLinearGradient(0, 0, 0, h)
            g.addColorStop(0, "#FFFFFF")
            g.addColorStop(1, "#DCE8F4")
            c.fillStyle = g
            c.fill()
        }
    }

    // Осыпание: несколько комочков падают вниз и тают
    Item {
        id: crumbs
        property real level: 1
        anchors.fill: parent
        Repeater {
            id: rep
            model: 9
            delegate: Rectangle {
                required property int index
                property real fy: 0
                property real fx: 0
                x: (index + 0.5) / rep.count * cap.width + fx
                y: cap.height - height + fy
                width: (3 + (index * 7 % 5)) * cap.uiScale * (0.6 + crumbs.level * 0.6)
                height: width
                radius: width / 2
                color: "#F4F8FC"
                opacity: fall.running ? 1 - fy / (60 * cap.uiScale) : 0
            }
        }
    }
    ParallelAnimation {
        id: fall
        property real t: 0
        NumberAnimation { target: fall; property: "t"; from: 0; to: 1; duration: 650; easing.type: Easing.InQuad }
        onStarted: cap.layoutCrumbs(0)
    }
    Connections {
        target: fall
        function onTChanged() { cap.layoutCrumbs(fall.t) }
    }
    function layoutCrumbs(t) {
        for (let i = 0; i < rep.count; i++) {
            const it = rep.itemAt(i)
            if (!it) continue
            it.fy = t * (50 + (i * 13 % 17)) * uiScale
            it.fx = t * ((i * 11 % 9) - 4) * 3 * uiScale
        }
    }
}
