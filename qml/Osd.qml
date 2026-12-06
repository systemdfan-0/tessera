import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Индикатор громкости, микрофона и яркости в стиле Metro «плитка и край»:
// тёмная плоская плитка по центру у нижнего края (верхний левый угол на
// экране «Пуск» занят заголовком, поэтому выбран нижний центр — как у
// современных Windows), глиф, тонкая полоса с акцентной заливкой, проценты
// и акцентная линия края. Появляется мгновенно, живёт 1,6 с после последнего
// нажатия клавиши и исчезает коротким затуханием.
Window {
    id: osd

    property real uiScale: 1
    // volume | mute | brightness | mic
    property string kind: "volume"
    // Для --view osd:<kind>: фиксированные значения без backend.
    property string previewKind: ""
    property real previewValue: 0.55
    property bool previewMuted: false

    // Отладочный маркер для --screenshot: окно накладывается на снимок
    // главного окна (см. src/main.cpp). OSD стоит по центру у нижнего края.
    objectName: "tesseraDebugOverlay"
    readonly property string tesseraOverlayAnchor: "bottomCenter"
    // В сеансе с панелью задач OSD висит над ней, в снимке --windowed — у края.
    readonly property int bottomMargin: Math.round(24 * uiScale)
        + (Theme.taskbar && !Shell.windowed ? Math.round(Theme.taskbarBaseHeight * uiScale) : 0)
    readonly property int tesseraOverlayMargin: bottomMargin
    // Layer-shell: единственный горизонтальный якорь — левый, поэтому центр
    // получаем отступом (Screen.width уже в логических пикселях).
    readonly property int osdLeftMargin: Math.max(0, Math.round((Screen.width - width) / 2))

    readonly property bool previewMode: previewKind !== ""
    readonly property string activeKind: previewMode ? previewKind : kind
    readonly property bool mutedShown: previewMode ? previewMuted
        : (activeKind === "mic" ? QuickSettings.micMuted
           : (activeKind === "brightness" ? false : QuickSettings.muted))
    readonly property real gaugeValue: {
        if (activeKind === "mic") return mutedShown ? 0 : 1
        if (previewMode) return previewValue
        return activeKind === "brightness" ? QuickSettings.brightness : QuickSettings.volume
    }
    readonly property string glyphKind: activeKind === "mic" ? "mic"
        : activeKind === "brightness" ? "sun"
        : (mutedShown ? "muted" : "speaker")
    readonly property string titleText: {
        if (activeKind === "brightness") return "Яркость"
        if (activeKind === "mic") return mutedShown ? "Микрофон выключен" : "Микрофон включён"
        if (activeKind === "mute") return mutedShown ? "Звук выключен" : "Звук включён"
        return "Громкость"
    }
    readonly property string valueText: {
        if (activeKind === "mic") return mutedShown ? "Выкл" : "Вкл"
        return Math.round(Math.max(0, Math.min(1, gaugeValue)) * 100) + "%"
    }

    width: Math.round(320 * uiScale)
    height: Math.round(72 * uiScale)
    visible: false
    opacity: 1
    color: "transparent"
    title: "Tessera OSD"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus | Qt.Tool

    function applyLayerConfig() {
        Toplevels.configureOsdWindow(osd, osdLeftMargin, bottomMargin)
    }

    function show(kindName) {
        if (previewMode) return
        kind = kindName
        hideAnim.stop()
        applyLayerConfig()
        opacity = 1
        visible = true
        hideTimer.restart()
    }

    // Статичный кадр для --screenshot: не исчезает и не трогает систему.
    function showPreview(kindName) {
        previewKind = kindName
        previewValue = kindName === "brightness" ? 0.72 : 0.55
        previewMuted = kindName === "mute"
        hideTimer.stop()
        hideAnim.stop()
        applyLayerConfig()
        opacity = 1
        visible = true
    }

    Component.onCompleted: {
        applyLayerConfig()
        if (Shell.windowed && Shell.startView.startsWith("osd:"))
            showPreview(Shell.startView.substring(4))
    }
    onWidthChanged: applyLayerConfig()
    onHeightChanged: applyLayerConfig()

    Timer {
        id: hideTimer
        interval: 1600
        repeat: false
        onTriggered: if (!osd.previewMode && osd.visible) hideAnim.restart()
    }

    NumberAnimation {
        id: hideAnim
        target: osd
        property: "opacity"
        to: 0
        duration: Theme.motionFast
        onFinished: {
            osd.visible = false
            osd.opacity = 1
        }
    }

    // Плоская тёмная плитка: без скруглений и теней.
    Rectangle {
        id: tile
        anchors.fill: parent
        color: Theme.surface
        border.width: 1
        border.color: Theme.line

        // Акцентная линия прикреплённого края.
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.max(2, Math.round(Theme.edgeLine * osd.uiScale))
            color: Theme.accent
        }

        Canvas {
            id: glyphCanvas
            width: Math.round(38 * osd.uiScale)
            height: width
            anchors.left: parent.left
            anchors.leftMargin: Math.round(18 * osd.uiScale)
            anchors.verticalCenter: parent.verticalCenter

            function paintGlyph() {
                const ctx = getContext("2d")
                if (!ctx) return
                const s = width / 48.0
                ctx.clearRect(0, 0, width, height)
                ctx.save()
                ctx.scale(s, s)
                const tint = osd.mutedShown ? Theme.dim : Theme.fg
                ctx.fillStyle = tint
                ctx.strokeStyle = tint

                if (osd.glyphKind === "mic") {
                    ctx.beginPath()
                    ctx.arc(24, 10, 5, Math.PI, 0, false)
                    ctx.lineTo(29, 25)
                    ctx.arc(24, 25, 5, 0, Math.PI, false)
                    ctx.closePath()
                    ctx.fill()
                    ctx.lineWidth = 2.5
                    ctx.beginPath()
                    ctx.moveTo(24, 31)
                    ctx.lineTo(24, 37)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(16, 37)
                    ctx.lineTo(32, 37)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.arc(24, 26, 10, 0.12 * Math.PI, 0.88 * Math.PI, false)
                    ctx.stroke()
                    if (osd.mutedShown) {
                        ctx.strokeStyle = Theme.danger
                        ctx.lineWidth = 3
                        ctx.beginPath()
                        ctx.moveTo(13, 7)
                        ctx.lineTo(35, 39)
                        ctx.stroke()
                    }
                } else if (osd.glyphKind === "sun") {
                    ctx.beginPath()
                    ctx.arc(24, 24, 8, 0, 2 * Math.PI)
                    ctx.fill()
                    ctx.lineWidth = 2.5
                    for (let i = 0; i < 8; ++i) {
                        const a = i * Math.PI / 4
                        ctx.beginPath()
                        ctx.moveTo(24 + Math.cos(a) * 12, 24 + Math.sin(a) * 12)
                        ctx.lineTo(24 + Math.cos(a) * 16, 24 + Math.sin(a) * 16)
                        ctx.stroke()
                    }
                } else {
                    // Динамик; при mute вместо звуковых дуг — крестик.
                    ctx.beginPath()
                    ctx.moveTo(5, 19)
                    ctx.lineTo(14, 19)
                    ctx.lineTo(24, 9)
                    ctx.lineTo(24, 39)
                    ctx.lineTo(14, 29)
                    ctx.lineTo(5, 29)
                    ctx.closePath()
                    ctx.fill()
                    ctx.lineWidth = 2.5
                    if (osd.glyphKind === "muted") {
                        ctx.strokeStyle = Theme.danger
                        ctx.lineWidth = 3
                        ctx.beginPath()
                        ctx.moveTo(29, 17)
                        ctx.lineTo(41, 31)
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.moveTo(41, 17)
                        ctx.lineTo(29, 31)
                        ctx.stroke()
                    } else {
                        ctx.beginPath()
                        ctx.arc(25, 24, 7, -0.85, 0.85)
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.arc(25, 24, 14, -0.85, 0.85)
                        ctx.stroke()
                    }
                }
                ctx.restore()
            }

            onPaint: paintGlyph()
            onAvailableChanged: if (available) requestPaint()
            onWidthChanged: if (available) requestPaint()
            onHeightChanged: if (available) requestPaint()
            Connections {
                target: osd
                function onGlyphKindChanged() { if (glyphCanvas.available) glyphCanvas.requestPaint() }
            }
        }

        Item {
            id: content
            anchors.left: glyphCanvas.right
            anchors.leftMargin: Math.round(14 * osd.uiScale)
            anchors.right: parent.right
            anchors.rightMargin: Math.round(16 * osd.uiScale)
            anchors.top: parent.top
            anchors.bottom: parent.bottom

            Text {
                id: titleLabel
                anchors.top: parent.top
                anchors.topMargin: Math.round(9 * osd.uiScale)
                width: parent.width
                text: osd.titleText
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(Theme.typeLabel * osd.uiScale)
                elide: Text.ElideRight
            }

            Text {
                id: valueLabel
                anchors.top: titleLabel.bottom
                anchors.topMargin: Math.round(1 * osd.uiScale)
                width: parent.width
                text: osd.valueText
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.DemiBold
                font.pixelSize: Math.round(Theme.typeSubtitle * osd.uiScale)
                elide: Text.ElideRight
            }

            // Тонкая полоса с акцентной заливкой — видно, сколько осталось.
            Rectangle {
                id: track
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Math.round(10 * osd.uiScale)
                height: Math.max(2, Math.round(3 * osd.uiScale))
                color: Theme.well

                Rectangle {
                    width: Math.round(track.width * Math.max(0, Math.min(1, osd.gaugeValue)))
                    height: parent.height
                    color: Theme.accent
                }
            }
        }

        Accessible.role: Accessible.Notification
        Accessible.name: osd.titleText + " " + osd.valueText
    }
}
