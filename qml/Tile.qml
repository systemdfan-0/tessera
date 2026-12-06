import QtQuick
import Tessera
import Tessera.Core

// Одна плитка: наклон при нажатии, вход «веером», поворот при запуске, перетаскивание
Item {
    id: root
    property var tile: ({})
    property int packX: 0
    property int packY: 0
    property real homeX: 0
    property real homeY: 0
    property real uiScale: 1
    property bool editing: false
    property bool selected: false
    property bool capSnow: true
    // «Пуск под музыку»: лёгкое дыхание по басу и вспышка на долю
    property real pulse: 0
    // стиль «Стекло»
    property var glassBackdrop: null
    property point pointer
    property real scrollX: 0
    // Виден ли сейчас этот прямоугольник под курсором — по этому флагу экран
    // гасит подсветку обоев, чтобы свет под плиткой не рисовался дважды.
    readonly property bool hovered: area ? area.containsMouse : false
    readonly property bool glass: Theme.tileStyle === "glass" && glassBackdrop !== null
    readonly property real pulseWeight: 0.5 + ((packX * 7 + packY * 3) % 5) / 8
    function flash() { flashAnim.restart() }
    readonly property bool live: !tile.still && Window.window && Window.window.visible

    signal activated()
    signal contextRequested()
    signal dragStarted()
    signal dragMoved(real sceneX)
    signal dragFinished(real sceneX, real sceneY)

    x: homeX
    y: homeY
    z: area.drag.active ? 100 : 0

    // ---------- анимации входа и выхода ----------
    property real flip: 0      // поворот вокруг левого края (турникет)
    property real shift: 0     // сдвиг при влёте
    property real fade: 1
    function flyIn(delay) {
        outAnim.stop()
        flip = -62; shift = 90 * uiScale; fade = 0
        inAnim.delay = delay
        inAnim.restart()
    }
    function turnOut(delay) {
        snowCap.shake()
        inAnim.stop()
        outAnim.delay = delay
        outAnim.restart()
    }
    SequentialAnimation {
        id: inAnim
        property int delay: 0
        PauseAnimation { duration: inAnim.delay }
        ParallelAnimation {
            NumberAnimation { target: root; property: "flip"; to: 0; duration: 620; easing.type: Easing.OutQuint }
            NumberAnimation { target: root; property: "shift"; to: 0; duration: 620; easing.type: Easing.OutQuint }
            NumberAnimation { target: root; property: "fade"; to: 1; duration: 260 }
        }
    }
    SequentialAnimation {
        id: outAnim
        property int delay: 0
        PauseAnimation { duration: outAnim.delay }
        ParallelAnimation {
            NumberAnimation { target: root; property: "flip"; to: 80; duration: 260; easing.type: Easing.InCubic }
            NumberAnimation { target: root; property: "fade"; to: 0; duration: 260; easing.type: Easing.InCubic }
        }
    }

    // ---------- «стена плиток»: переворот волной при простое ----------
    property real waveFlip: 0
    function wave(delay) {
        if (waveAnim.running || area.pressed || area.drag.active) return
        waveAnim.delay = delay
        waveAnim.restart()
    }
    SequentialAnimation {
        id: waveAnim
        property int delay: 0
        PauseAnimation { duration: waveAnim.delay }
        NumberAnimation { target: root; property: "waveFlip"; from: 0; to: 360; duration: 1100; easing.type: Easing.InOutCubic }
        ScriptAction { script: root.waveFlip = 0 }
    }

    // ---------- наклон при нажатии ----------
    property real tiltX: 0
    property real tiltY: 0
    property real tiltA: 0
    property real press: 1
    Behavior on tiltA { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
    Behavior on press { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }

    Rectangle {
        id: face
        width: root.width
        height: root.height
        color: root.glass ? "transparent" : Theme.tileColor(root.tile)
        opacity: root.fade
        antialiasing: true
        Behavior on color { ColorAnimation { duration: 300 } }

        transform: [
            Rotation { origin.x: face.width / 2; origin.y: face.height / 2; axis { x: root.tiltX; y: root.tiltY; z: 0 } angle: root.tiltA },
            Rotation { origin.x: 0; origin.y: face.height / 2; axis { x: 0; y: 1; z: 0 } angle: root.flip },
            Rotation { origin.x: face.width / 2; origin.y: face.height / 2; axis { x: 1; y: 0; z: 0 } angle: root.waveFlip },
            Translate { x: root.shift },
            Scale {
                origin.x: face.width / 2; origin.y: face.height / 2
                xScale: root.press * (root.editing && !area.drag.active ? 0.92 : 1) * (1 + root.pulse * 0.022 * root.pulseWeight)
                yScale: xScale
                Behavior on xScale { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            }
        ]

        Loader {
            anchors.fill: parent
            active: root.glass
            sourceComponent: GlassTile {
                source: root.glassBackdrop
                tint: Theme.tileColor(root.tile)
                tintAlpha: 0.35
                pointer: root.pointer
                uiScale: root.uiScale
                tileRect: {
                    void root.x; void root.y; void root.scrollX; void root.shift; void root.width; void root.height
                    const p = root.mapToItem(null, 0, 0)
                    return Qt.rect(p.x, p.y, root.width, root.height)
                }
            }
        }
        // Своя картинка — фоном под содержимым плитки (PreserveAspectCrop).
        Image {
            anchors.fill: parent
            visible: !!root.tile.image
            source: root.tile.image || ""
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            sourceSize: Qt.size(Math.ceil(width * 1.5), Math.ceil(height * 1.5))
        }
        // Затемнение снизу, чтобы подпись поверх картинки оставалась читаемой.
        Rectangle {
            visible: !!root.tile.image && root.tile.size !== "small"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: parent.height * 0.45
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.55) }
            }
        }
        Loader {
            id: content
            anchors.fill: parent
            clip: true
            sourceComponent: {
                switch (root.tile.type) {
                case "clock": return clockC
                case "photos": return photosC
                case "music": return musicC
                case "system": return systemC
                case "folder": return folderC
                case "stack": return stackC
                case "updates": return updatesC
                case "notifications": return notificationsC
                case "weather": return weatherC
                case "pomodoro": return pomodoroC
                case "custom": return customC
                default: return appC
                }
            }
        }

        SnowCap {
            id: snowCap
            width: parent.width
            uiScale: root.uiScale
            active: Theme.snow && root.capSnow
        }

        Rectangle {
            id: flashRect
            anchors.fill: parent
            color: "#FFFFFF"
            opacity: 0
            NumberAnimation { id: flashAnim; target: flashRect; property: "opacity"; from: 0.2; to: 0; duration: 420; easing.type: Easing.OutCubic }
        }

        // рамка при наведении
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.width: Math.max(2, 2 * root.uiScale)
            border.color: Qt.rgba(1, 1, 1, area.containsMouse && !area.pressed ? 0.42 : 0)
            Behavior on border.color { ColorAnimation { duration: 120 } }
        }

        // отметка выбранной плитки в режиме правки
        Item {
            visible: root.selected
            anchors.fill: parent
            Rectangle { anchors.fill: parent; color: "transparent"; border.width: 3 * root.uiScale; border.color: Theme.fg }
            Canvas {
                id: check
                anchors.right: parent.right
                anchors.top: parent.top
                width: 34 * root.uiScale; height: width
                onWidthChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d"), w = width
                    c.reset()
                    c.fillStyle = "#FFFFFF"
                    c.beginPath(); c.moveTo(0, 0); c.lineTo(w, 0); c.lineTo(w, w); c.closePath(); c.fill()
                    c.strokeStyle = "#000000"; c.lineWidth = w * 0.07
                    c.beginPath(); c.moveTo(w * 0.55, w * 0.27); c.lineTo(w * 0.68, w * 0.4); c.lineTo(w * 0.88, w * 0.16); c.stroke()
                }
            }
        }
    }

    Component { id: appC; AppTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: clockC; ClockTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: photosC; PhotosTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: musicC; MusicTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: systemC; SystemTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: folderC; FolderTile { tile: root.tile; uiScale: root.uiScale } }
    Component { id: updatesC; UpdatesTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: notificationsC; NotificationsTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: weatherC; WeatherTile { tile: root.tile; uiScale: root.uiScale; live: root.live } }
    Component { id: pomodoroC; PomodoroTile { tile: root.tile; uiScale: root.uiScale } }
    Component { id: stackC; StackTile { tile: root.tile; uiScale: root.uiScale } }
    Component { id: customC; CustomTile { tile: root.tile; uiScale: root.uiScale } }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor
        drag.target: pressedButtons & Qt.LeftButton ? root : null
        drag.threshold: 10 * root.uiScale
        property bool moved: false

        onPressed: (m) => {
            moved = false
            if (m.button !== Qt.LeftButton) return
            const dx = (m.x - width / 2) / (width / 2), dy = (m.y - height / 2) / (height / 2)
            const d = Math.sqrt(dx * dx + dy * dy)
            if (d < 0.35) { root.press = 0.95; root.tiltA = 0 }
            else { root.tiltX = -dy; root.tiltY = dx; root.tiltA = 11 * Math.min(1, d); root.press = 0.985 }
            snowCap.shake()
        }
        onPositionChanged: (m) => {
            if (drag.active) {
                if (!moved) { moved = true; root.tiltA = 0; root.press = 1.04; root.dragStarted() }
                root.dragMoved(root.mapToItem(null, m.x, m.y).x)
            }
        }
        onReleased: (m) => {
            root.tiltA = 0; root.press = 1
            if (moved) {
                const c = root.mapToItem(null, root.width / 2, root.height / 2)
                root.x = Qt.binding(() => root.homeX)
                root.y = Qt.binding(() => root.homeY)
                root.dragFinished(c.x, c.y)
                return
            }
            if (!containsMouse) return
            if (m.button === Qt.RightButton) root.contextRequested()
            else root.activated()
        }
        onCanceled: { root.tiltA = 0; root.press = 1 }
        onPressAndHold: (m) => { if (!moved) root.contextRequested() }
    }

    Accessible.role: Accessible.Button
    Accessible.name: tile.type === "app" ? (Apps.get(tile.appId).name || "") : tile.type === "stack" ? (tile.title || "Папка") : tile.type === "custom" ? (tile.title || tile.target || "Своя плитка") : tile.type
}
