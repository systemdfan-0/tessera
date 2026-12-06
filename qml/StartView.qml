import QtQuick
import Tessera
import Tessera.Core
import "Pack.js" as Pack

// Начальный экран: группы плиток, которые листаются по горизонтали
Item {
    id: view
    property var groups: []
    property bool editing: false
    property string selectedKey: ""
    property bool moreTiles: false
    property real uiScale: 1
    readonly property real scrollX: flick.contentX

    signal activated(var tile, rect rect)
    signal contextRequested(var tile)
    signal moved(string key, int group, int index)
    signal merged(string key, string targetKey)
    signal renamed(int group, string title)
    signal backgroundClicked()
    signal backgroundMenu(real x, real y)

    readonly property real leftPad: 120 * uiScale
    readonly property real gap: 8 * uiScale
    readonly property real groupGap: 72 * uiScale
    readonly property int rows: moreTiles ? 10 : 8
    readonly property real titleH: 46 * uiScale
    readonly property real cell: Math.max(34, Math.min(78 * uiScale, (height - titleH - (rows - 1) * gap) / rows))
    readonly property real gridH: rows * cell + (rows - 1) * gap
    // Сетка рассчитана на 8 рядов по 78 px (≈1080 строк). На низком экране
    // ячейка ужимается, и содержимое плиток масштабируется вместе с ней, а не
    // по общему uiScale — иначе текст плиток не помещается.
    readonly property real tileScale: Math.min(uiScale, cell / 78)
    readonly property real gridTop: Math.max(titleH, (height - gridH) / 2 + titleH / 2)
    property bool dragging: false
    property real pulse: 0
    property var glassBackdrop: null
    property point pointer
    // Сколько плиток сейчас под курсором (обычно 0 или 1). Нужно, чтобы фон не
    // дублировал блик плитки: при стеклянных плитках подсветка обоев гаснет.
    readonly property int hoveredTiles: {
        let n = 0
        for (let g = 0; g < groupRep.count; g++) {
            const gi = groupRep.itemAt(g)
            if (!gi) continue
            for (let t = 0; t < gi.tileRep.count; t++) {
                const ti = gi.tileRep.itemAt(t)
                if (ti && ti.hovered) n++
            }
        }
        return n
    }
    // на сильную долю вспыхивают одна-две случайные плитки
    function beat() {
        const ts = allTiles()
        for (let i = 0; i < Math.min(2, ts.length); i++) ts[Math.floor(Math.random() * ts.length)].flash()
    }

    function unit(n) { return n * cell + (n - 1) * gap }

    // ---------- движение ----------
    function allTiles() {
        const out = []
        for (let g = 0; g < groupRep.count; g++) {
            const gi = groupRep.itemAt(g)
            if (!gi) continue
            for (let t = 0; t < gi.tileRep.count; t++) { const ti = gi.tileRep.itemAt(t); if (ti) out.push(ti) }
        }
        return out
    }
    function enter() {
        // Плитки влетают справа, каждая колонка чуть позже — фирменный вход Metro
        Qt.callLater(function () {
            const ts = allTiles()
            for (const t of ts) {
                const sx = t.mapToItem(view, 0, 0).x
                t.flyIn(Math.min(420, Math.max(0, sx) / Math.max(800, view.width) * 300 + (t.packY % 4) * 14))
            }
        })
    }
    // Волна переворотов от случайной точки: ближние плитки раньше, примерно половина плиток
    function wave() {
        const ts = allTiles().filter(t => { const p = t.mapToItem(view, 0, 0); return p.x + t.width > 0 && p.x < view.width })
        if (ts.length === 0) return
        const o = ts[Math.floor(Math.random() * ts.length)].mapToItem(view, 0, 0)
        for (const t of ts) {
            if (Math.random() > 0.5) continue
            const p = t.mapToItem(view, t.width / 2, t.height / 2)
            const d = Math.sqrt((p.x - o.x) * (p.x - o.x) + (p.y - o.y) * (p.y - o.y)) / uiScale
            t.wave(Math.round(d * 0.9 + Math.random() * 120))
        }
    }
    function leave() {
        const ts = allTiles()
        for (const t of ts) {
            const sx = t.mapToItem(view, 0, 0).x
            t.turnOut(Math.min(220, Math.max(0, sx) / Math.max(800, view.width) * 200))
        }
    }

    // ---------- перетаскивание ----------
    function dropAt(key, sceneX, sceneY) {
        const p = row.mapFromItem(null, sceneX, sceneY)
        let g = -1
        for (let i = 0; i < groupRep.count; i++) {
            const gi = groupRep.itemAt(i)
            if (p.x < gi.x + gi.width + groupGap / 2) { g = i; break }
        }
        if (g < 0) {
            const last = groupRep.itemAt(groupRep.count - 1)
            g = (p.x > last.x + last.width + groupGap * 0.6) ? groupRep.count : groupRep.count - 1
        }
        if (g >= groupRep.count) { moved(key, g, 0); return }
        const gi = groupRep.itemAt(g)
        const lx = p.x - gi.x, ly = p.y - gi.y - gridTop
        const tiles = groups[g].tiles, pos = gi.packed.pos
        // бросили точно на плитку — собираем папку
        let dragged = null
        for (const grp of groups) for (const t of grp.tiles) if (t.key === key) dragged = t
        if (dragged && dragged.type === "app") {
            for (let k = 0; k < tiles.length; k++) {
                if (tiles[k].key === key || (tiles[k].type !== "app" && tiles[k].type !== "stack")) continue
                const cx = pos[k].x * (cell + gap) + unit(pos[k].w) / 2, cy = pos[k].y * (cell + gap) + unit(pos[k].h) / 2
                if (Math.abs(lx - cx) < unit(pos[k].w) * 0.3 && Math.abs(ly - cy) < unit(pos[k].h) * 0.3) { merged(key, tiles[k].key); return }
            }
        }
        let best = tiles.length, bestD = 1e12
        for (let k = 0; k < tiles.length; k++) {
            if (tiles[k].key === key) continue
            const cx = pos[k].x * (cell + gap) + unit(pos[k].w) / 2, cy = pos[k].y * (cell + gap) + unit(pos[k].h) / 2
            const d = (cx - lx) * (cx - lx) + (cy - ly) * (cy - ly)
            if (d < bestD) { bestD = d; best = (lx > cx + unit(pos[k].w) / 4 || (Math.abs(lx - cx) < unit(pos[k].w) / 4 && ly > cy)) ? k + 1 : k }
        }
        moved(key, g, best)
    }

    // фон: щелчок по пустому месту
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (m) => { if (m.button === Qt.RightButton) view.backgroundMenu(m.x, m.y); else view.backgroundClicked() }
        onPressAndHold: (m) => view.backgroundMenu(m.x, m.y)
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: row.width + view.leftPad * 1.5
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        interactive: !view.dragging
        clip: false
        property real target: 0

        NumberAnimation { id: scrollAnim; target: flick; property: "contentX"; duration: 420; easing.type: Easing.OutCubic }
        function scrollBy(d) {
            const max = Math.max(0, contentWidth - width)
            target = Math.max(0, Math.min(max, (scrollAnim.running ? target : contentX) + d))
            scrollAnim.stop(); scrollAnim.to = target; scrollAnim.start()
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (e) => {
                const d = Math.abs(e.angleDelta.x) > Math.abs(e.angleDelta.y) ? -e.angleDelta.x : -e.angleDelta.y
                flick.scrollBy(d * 1.6 * view.uiScale)
            }
        }

        MouseArea {
            width: Math.max(flick.width, flick.contentWidth)
            height: flick.height
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: (m) => { const p = mapToItem(view, m.x, m.y); if (m.button === Qt.RightButton) view.backgroundMenu(p.x, p.y); else view.backgroundClicked() }
            onPressAndHold: (m) => { const p = mapToItem(view, m.x, m.y); view.backgroundMenu(p.x, p.y) }
        }

        Row {
            id: row
            x: view.leftPad
            spacing: view.groupGap
            height: parent.height

            Repeater {
                id: groupRep
                model: view.groups
                delegate: Item {
                    id: groupItem
                    required property var modelData
                    required property int index
                    property alias tileRep: tileRep
                    property var packed: Pack.pack(modelData.tiles, view.rows)
                    width: view.unit(packed.cols)
                    height: view.height
                    z: view.dragging ? (containsDrag ? 10 : 1) : 0
                    property bool containsDrag: false

                    // Название группы: в режиме правки можно переименовать
                    TextInput {
                        id: title
                        y: view.gridTop - view.titleH
                        width: parent.width
                        text: groupItem.modelData.title || ""
                        color: Theme.fg
                        font.family: Theme.font
                        font.weight: Font.Light
                        font.pixelSize: 21 * view.uiScale
                        readOnly: !view.editing
                        selectByMouse: view.editing
                        clip: true
                        onEditingFinished: if (text !== (groupItem.modelData.title || "")) view.renamed(groupItem.index, text)
                        Text {
                            visible: view.editing && !parent.text && !parent.activeFocus
                            text: "Назовите группу"
                            color: Theme.dim
                            font: parent.font
                        }
                        Rectangle {
                            visible: view.editing
                            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.bottomMargin: -4
                            height: 1; color: parent.activeFocus ? Theme.fg : Theme.faint
                        }
                    }

                    Repeater {
                        id: tileRep
                        model: groupItem.modelData.tiles
                        delegate: Tile {
                            required property var modelData
                            required property int index
                            tile: modelData
                            packX: groupItem.packed.pos[index].x
                            packY: groupItem.packed.pos[index].y
                            homeX: packX * (view.cell + view.gap)
                            homeY: view.gridTop + packY * (view.cell + view.gap)
                            width: view.unit(groupItem.packed.pos[index].w)
                            height: view.unit(groupItem.packed.pos[index].h)
                            uiScale: view.tileScale
                            pulse: view.pulse
                            glassBackdrop: view.glassBackdrop
                            pointer: view.pointer
                            scrollX: flick.contentX
                            editing: view.editing
                            selected: view.selectedKey === modelData.key
                            onActivated: { const p = mapToItem(null, 0, 0); view.activated(modelData, Qt.rect(p.x, p.y, width, height)) }
                            onContextRequested: view.contextRequested(modelData)
                            onDragStarted: { view.dragging = true; groupItem.containsDrag = true }
                            onDragMoved: (sx) => view.dragMovedAt(sx)
                            onDragFinished: (sx, sy) => { view.dragging = false; view.edgeVel = 0; groupItem.containsDrag = false; view.dropAt(modelData.key, sx, sy) }
                        }
                    }
                }
            }
        }
    }

    // Автопрокрутка, когда тащим плитку к краю экрана
    property real edgeVel: 0
    function dragMovedAt(sceneX) {
        const x = view.mapFromItem(null, sceneX, 0).x, zone = 90 * uiScale
        edgeVel = x < zone ? -(zone - x) / zone * 18 : x > width - zone ? (x - width + zone) / zone * 18 : 0
    }
    Timer {
        interval: 16; repeat: true
        running: view.dragging && view.edgeVel !== 0
        onTriggered: {
            const max = Math.max(0, flick.contentWidth - flick.width)
            flick.contentX = Math.max(0, Math.min(max, flick.contentX + view.edgeVel))
        }
    }
}
