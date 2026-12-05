import QtQuick

// Простые плоские значки погоды в духе Metro: белые линии и заливки
Canvas {
    id: ic
    property string kind: "clear"
    property bool day: true
    onKindChanged: requestPaint()
    onDayChanged: requestPaint()
    onWidthChanged: requestPaint()
    onPaint: {
        const c = getContext("2d"), s = Math.min(width, height)
        c.reset()
        c.save()
        c.translate((width - s) / 2, (height - s) / 2)
        c.scale(s / 100, s / 100)
        c.fillStyle = "#FFFFFF"; c.strokeStyle = "#FFFFFF"; c.lineCap = "round"
        function sun(x, y, r) {
            if (!ic.day) {  // луна
                c.beginPath(); c.arc(x, y, r * 1.2, 0, Math.PI * 2); c.fill()
                c.save(); c.globalCompositeOperation = "destination-out"
                c.beginPath(); c.arc(x + r * 0.7, y - r * 0.5, r * 1.05, 0, Math.PI * 2); c.fill(); c.restore()
                return
            }
            c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2); c.fill()
            c.lineWidth = 5
            for (let i = 0; i < 8; i++) {
                const a = i * Math.PI / 4
                c.beginPath(); c.moveTo(x + Math.cos(a) * r * 1.45, y + Math.sin(a) * r * 1.45)
                c.lineTo(x + Math.cos(a) * r * 1.9, y + Math.sin(a) * r * 1.9); c.stroke()
            }
        }
        function cloud(x, y, k, alpha) {
            c.globalAlpha = alpha
            c.beginPath()
            c.arc(x - 18 * k, y + 4 * k, 14 * k, 0, Math.PI * 2)
            c.arc(x + 2 * k, y - 6 * k, 20 * k, 0, Math.PI * 2)
            c.arc(x + 22 * k, y + 5 * k, 13 * k, 0, Math.PI * 2)
            c.rect(x - 18 * k, y + 4 * k, 40 * k, 14 * k)
            c.fill()
            c.globalAlpha = 1
        }
        switch (ic.kind) {
        case "clear": sun(50, 50, 20); break
        case "partly": sun(36, 36, 15); cloud(58, 60, 1, 1); break
        case "cloud": cloud(44, 44, 0.8, 0.6); cloud(56, 58, 1, 1); break
        case "fog":
            c.lineWidth = 6
            for (let i = 0; i < 4; i++) { c.beginPath(); c.moveTo(18 + (i % 2) * 8, 32 + i * 13); c.lineTo(82 - ((i + 1) % 2) * 8, 32 + i * 13); c.stroke() }
            break
        case "rain":
            cloud(50, 40, 1, 1); c.lineWidth = 5
            for (let i = 0; i < 4; i++) { c.beginPath(); c.moveTo(30 + i * 13, 70); c.lineTo(25 + i * 13, 86); c.stroke() }
            break
        case "snow":
            cloud(50, 40, 1, 1)
            for (let i = 0; i < 4; i++) { c.beginPath(); c.arc(30 + i * 13, 74 + (i % 2) * 9, 4, 0, Math.PI * 2); c.fill() }
            break
        case "storm":
            cloud(50, 38, 1, 1)
            c.beginPath(); c.moveTo(52, 60); c.lineTo(40, 80); c.lineTo(50, 80); c.lineTo(44, 96); c.lineTo(62, 72); c.lineTo(52, 72); c.lineTo(58, 60); c.closePath(); c.fill()
            break
        }
        c.restore()
    }
}
