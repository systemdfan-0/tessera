import QtQuick
import Tessera
import Tessera.Core

// Экран ожидания в стиле Windows Phone: крупные часы и дата поверх обоев,
// текущий трек и погода; уезжает вверх с инерцией по свайпу, клику или клавише.
FocusScope {
    id: root

    property bool shown: false
    property real uiScale: 1
    // 0 — не включать автоматически по простою; > 0 — открывать через N минут простоя
    property int idleMinutes: 0
    property bool idleArmed: true
    property real wallpaperOffset: 0
    property point pointer: Qt.point(width / 2, height / 2)
    property date now: new Date()

    signal dismissed()

    visible: shown || dismissAnim.running
    focus: shown
    clip: true

    readonly property var _days: ["Воскресенье", "Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота"]
    readonly property var _months: ["января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа", "сентября", "октября", "ноября", "декабря"]
    function _two(n) { return n < 10 ? "0" + n : "" + n }

    readonly property bool hasMedia: Media.hasPlayer && (Media.title !== "" || Media.artist !== "")
    readonly property bool hasWeather: Weather.place !== null && !isNaN(Weather.temp)

    function open() {
        dismissAnim.stop()
        snapAnim.stop()
        enterAnim.stop()
        now = new Date()
        sheet.y = -Math.min(120 * uiScale, Math.max(40, height * 0.14))
        sheet.opacity = 0
        shown = true
        enterAnim.restart()
        root.forceActiveFocus()
    }

    function dismiss(velocityPxPerMs) {
        if (!shown || dismissAnim.running) return
        enterAnim.stop()
        snapAnim.stop()
        const h = Math.max(1, root.height)
        const remaining = Math.max(1, h + sheet.y)
        const v = Math.max(0.4, Number(velocityPxPerMs) || 0)
        const est = velocityPxPerMs > 0.25 ? remaining / v : 360
        dismissAnim.duration = Math.round(Math.max(240, Math.min(460, est)))
        dismissAnim.to = -h
        dismissAnim.restart()
    }

    function resetIdle() {
        if (idleMinutes > 0 && idleArmed && !shown) idleTimer.restart()
        else idleTimer.stop()
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.visible
        triggeredOnStart: true
        onTriggered: root.now = new Date()
    }

    Timer {
        id: idleTimer
        interval: Math.max(1, root.idleMinutes) * 60000
        repeat: false
        running: root.idleMinutes > 0 && root.idleArmed && !root.shown
        onTriggered: root.open()
    }

    ParallelAnimation {
        id: enterAnim
        NumberAnimation { target: sheet; property: "y"; to: 0; duration: 440; easing.type: Easing.OutQuint }
        NumberAnimation { target: sheet; property: "opacity"; to: 1; duration: 300; easing.type: Easing.OutCubic }
    }

    NumberAnimation {
        id: dismissAnim
        target: sheet
        property: "y"
        duration: 360
        easing.type: Easing.OutQuint
        onFinished: {
            root.shown = false
            sheet.y = 0
            sheet.opacity = 1
            root.dismissed()
        }
    }

    NumberAnimation {
        id: snapAnim
        target: sheet
        property: "y"
        to: 0
        duration: 280
        easing.type: Easing.OutCubic
    }

    Keys.onPressed: (e) => {
        if (root.shown && !e.isAutoRepeat) {
            e.accepted = true
            root.dismiss(0)
        }
    }

    Item {
        id: sheet
        width: root.width
        height: root.height

        // Фон = текущие обои с мягким затемнением для читаемости светлого шрифта
        Rectangle {
            anchors.fill: parent
            color: Theme.bg
        }
        Loader {
            anchors.fill: parent
            active: root.visible && Theme.wallpaper !== "none"
            sourceComponent: Wallpaper {
                offset: root.wallpaperOffset
                uiScale: root.uiScale
                pointer: root.pointer
                glowOn: false
                running: root.visible
            }
        }
        Backdrop {
            anchors.fill: parent
            offset: root.wallpaperOffset
            visible: Theme.pattern && Theme.wallpaper === "none"
        }

        // Градиентное затемнение поверх обоев
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.22) }
                GradientStop { position: 0.55; color: Qt.rgba(0, 0, 0, 0.34) }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.68) }
            }
        }

        // Нижний левый блок в духе Windows Phone: часы, дата, музыка и погода
        Column {
            id: infoCol
            anchors.left: parent.left
            anchors.leftMargin: 96 * root.uiScale
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 88 * root.uiScale
            width: Math.max(200, Math.min(parent.width - 192 * root.uiScale, 760 * root.uiScale))
            spacing: 0

            Text {
                id: clockText
                width: parent.width
                text: root.now.getHours() + ":" + root._two(root.now.getMinutes())
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(128 * root.uiScale)
                lineHeight: 0.92
            }

            Text {
                width: parent.width
                text: root._days[root.now.getDay()] + ", " + root.now.getDate() + " " + root._months[root.now.getMonth()]
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(32 * root.uiScale)
                elide: Text.ElideRight
            }

            Item { width: 1; height: 22 * root.uiScale; visible: root.hasMedia || root.hasWeather }

            Column {
                width: parent.width
                spacing: 10 * root.uiScale
                visible: root.hasMedia || root.hasWeather

                // Текущий трек из Media (MPRIS)
                Row {
                    width: parent.width
                    spacing: 10 * root.uiScale
                    visible: root.hasMedia

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: Media.playing ? "▶" : "♪"
                        color: Theme.accent
                        font.family: Theme.font
                        font.pixelSize: Math.round(16 * root.uiScale)
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - 28 * root.uiScale)
                        text: (Media.title || "Музыка") + (Media.artist && Media.artist.trim() ? " — " + Media.artist.trim() : "")
                        color: Qt.rgba(1, 1, 1, 0.92)
                        font.family: Theme.font
                        font.weight: Font.Normal
                        font.pixelSize: Math.round(18 * root.uiScale)
                        elide: Text.ElideRight
                    }
                }

                // Погода из Weather
                Row {
                    width: parent.width
                    spacing: 10 * root.uiScale
                    visible: root.hasWeather

                    WeatherIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 24 * root.uiScale
                        height: 24 * root.uiScale
                        kind: Weather.kind(Weather.code)
                        day: Weather.isDay
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - 34 * root.uiScale)
                        text: {
                            const parts = [Math.round(Weather.temp) + "°"]
                            const desc = Weather.describe(Weather.code)
                            if (desc) parts.push(desc)
                            if (Weather.place && Weather.place.name) parts.push(Weather.place.name)
                            return parts.join(" · ")
                        }
                        color: Qt.rgba(1, 1, 1, 0.88)
                        font.family: Theme.font
                        font.weight: Font.Light
                        font.pixelSize: Math.round(18 * root.uiScale)
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // Подсказка свайпа вверх по центру снизу
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24 * root.uiScale
            spacing: 4 * root.uiScale
            opacity: Math.max(0, Math.min(0.55, 0.55 * (1 + sheet.y / Math.max(1, 120 * root.uiScale))))

            Canvas {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 22 * root.uiScale
                height: 11 * root.uiScale
                onWidthChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    c.strokeStyle = "#FFFFFF"
                    c.lineWidth = Math.max(1.5, 2 * root.uiScale)
                    c.lineCap = "round"
                    c.lineJoin = "round"
                    c.beginPath()
                    c.moveTo(2, height - 2)
                    c.lineTo(width / 2, 2)
                    c.lineTo(width - 2, height - 2)
                    c.stroke()
                }
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Потяните вверх или нажмите любую клавишу"
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(13 * root.uiScale)
            }
        }

        MouseArea {
            id: swipeArea
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.PointingHandCursor

            property real startY: 0
            property real lastY: 0
            property double lastTime: 0
            property real velocity: 0
            property bool moved: false

            onPressed: (m) => {
                if (!root.shown || dismissAnim.running) return
                snapAnim.stop()
                startY = m.y
                lastY = m.y
                lastTime = Date.now()
                velocity = 0
                moved = false
            }

            onPositionChanged: (m) => {
                if (!pressed || !root.shown || dismissAnim.running) return
                const dy = m.y - startY
                if (Math.abs(dy) > 8 * root.uiScale) moved = true
                sheet.y = dy < 0 ? dy : Math.min(24 * root.uiScale, dy * 0.12)
                const t = Date.now()
                const dt = Math.max(1, t - lastTime)
                const instV = (lastY - m.y) / dt
                velocity = velocity * 0.4 + instV * 0.6
                lastY = m.y
                lastTime = t
            }

            onReleased: (m) => {
                if (!root.shown || dismissAnim.running) return
                if (!moved) {
                    root.dismiss(0)
                    return
                }
                if (-sheet.y > root.height * 0.20 || velocity > 0.65) {
                    root.dismiss(velocity)
                } else {
                    snapAnim.restart()
                }
            }

            onCanceled: {
                if (root.shown && !dismissAnim.running) snapAnim.restart()
            }
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (e) => {
                if (root.shown && e.angleDelta.y > 0) root.dismiss(0)
            }
        }
    }

    Accessible.role: Accessible.Pane
    Accessible.name: "Экран ожидания"
}
