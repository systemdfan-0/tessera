import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Все приложения: столбцы по буквам и поиск, как в Windows 8.1
Item {
    id: av
    property real uiScale: 1
    property bool shown: false
    property string selectedApp: ""
    property var pinnedCheck: function (id) { return false }
    readonly property string query: field.text.trim()

    signal launch(string appId)
    signal contextRequested(string appId)
    signal back()

    visible: opacity > 0
    opacity: shown ? 1 : 0
    enabled: shown
    Behavior on opacity { NumberAnimation { duration: 300 } }
    transform: Translate { y: av.shown ? 0 : av.height * 0.4; Behavior on y { NumberAnimation { duration: 520; easing.type: Theme.easeOut } } }

    function startSearch(text) { field.text = text; field.cursorPosition = field.text.length; field.forceActiveFocus() }
    function clear() { field.text = ""; grid.contentX = 0 }

    ListModel { id: items }
    signal done()
    property string toast: ""

    // Калькулятор: только цифры, скобки, операторы и несколько функций — никакого произвольного кода
    function calc(expr) {
        let e = expr.replace(/,/g, ".").replace(/\s+/g, "").replace(/×/g, "*").replace(/÷/g, "/").toLowerCase()
        if (!e || !/^[0-9+\-*\/%^().a-z]*$/.test(e)) return null
        const names = { sqrt: "Math.sqrt", sin: "Math.sin", cos: "Math.cos", tan: "Math.tan", log: "Math.log10", ln: "Math.log",
                        abs: "Math.abs", round: "Math.round", floor: "Math.floor", ceil: "Math.ceil", pi: "Math.PI", e: "Math.E" }
        let bad = false
        e = e.replace(/[a-z]+/g, function (w) { if (names[w]) return names[w]; bad = true; return w })
        if (bad) return null
        e = e.replace(/\^/g, "**")
        try {
            const v = Function('"use strict"; return (' + e + ')')()
            return (typeof v === "number" && isFinite(v)) ? v : null
        } catch (x) { return null }
    }
    function fmt(v) { return String(Number(v.toPrecision(12))).replace(".", ",") }

    function add(kind, o) {
        items.append({ kind: kind, appId: o.appId || "", name: o.name || "", iconName: o.iconName || "", letter: o.letter || "", payload: o.payload || "" })
    }
    function rebuild() {
        items.clear()
        const q = query
        if (q.startsWith(">")) {
            const term = q.startsWith(">>"), cmd = q.slice(term ? 2 : 1).trim()
            add("run", { name: cmd ? (term ? "Выполнить в терминале: " : "Выполнить: ") + cmd : "Напишите команду после «>». «>>» — в терминале",
                         iconName: "utilities-terminal", payload: cmd, letter: term ? "t" : "" })
            return
        }
        if (q.startsWith("=")) {
            const v = calc(q.slice(1))
            add("calc", { name: v === null ? "Напишите пример, например = 2^10 / 4" : "= " + fmt(v), iconName: "accessories-calculator", payload: v === null ? "" : fmt(v) })
            return
        }
        if (q.startsWith("?")) {
            const w = q.slice(1).trim()
            add("web", { name: w ? "Найти в интернете: " + w : "Напишите запрос после «?»", iconName: "web-browser", payload: w })
            return
        }
        if (q) {
            if (/[0-9][+\-*\/^%]/.test(q)) { const v = calc(q); if (v !== null) add("calc", { name: "= " + fmt(v), iconName: "accessories-calculator", payload: fmt(v) }) }
            const ids = Apps.search(q)
            for (const id of ids) { const a = Apps.get(id); add("app", { appId: id, name: a.name, iconName: a.iconName }) }
            add("web", { name: "Найти в интернете: " + q, iconName: "web-browser", payload: q })
            return
        }
        const all = Apps.all()
        let last = ""
        for (const a of all) {
            if (a.letter !== last) { add("head", { letter: a.letter }); last = a.letter }
            add("app", a)
        }
    }
    function execute(i) {
        const it = items.get(i)
        if (!it) return
        if (it.kind === "app") launch(it.appId)
        else if (it.kind === "run" && it.payload) { Launcher.runCommand(it.payload, it.letter === "t"); done() }
        else if (it.kind === "web" && it.payload) { Launcher.openPath("https://duckduckgo.com/?q=" + encodeURIComponent(it.payload)); done() }
        else if (it.kind === "calc" && it.payload) { clip.text = it.payload; clip.selectAll(); clip.copy(); toast = "Скопировано: " + it.payload; toastTimer.restart() }
    }
    TextInput { id: clip; visible: false }
    Timer { id: toastTimer; interval: 1800; onTriggered: av.toast = "" }
    onQueryChanged: { rebuild(); grid.contentX = 0 }
    Component.onCompleted: rebuild()
    Connections { target: Apps; function onReloaded() { av.rebuild() } }

    // Поиск в правом верхнем углу
    Rectangle {
        id: searchBox
        anchors.right: parent.right
        anchors.rightMargin: 60 * av.uiScale
        y: -84 * av.uiScale
        width: 330 * av.uiScale
        height: 38 * av.uiScale
        color: field.activeFocus ? "#FFFFFF" : Qt.rgba(1, 1, 1, 0.86)
        TextInput {
            id: field
            anchors.fill: parent
            anchors.leftMargin: 12 * av.uiScale
            anchors.rightMargin: 40 * av.uiScale
            verticalAlignment: TextInput.AlignVCenter
            color: "#000000"
            selectionColor: Theme.accent
            font.family: Theme.font
            font.pixelSize: 18 * av.uiScale
            clip: true
            Keys.onReturnPressed: if (items.count > 0) av.execute(0)
            Keys.onEscapePressed: (e) => { if (text) { text = ""; e.accepted = true } else e.accepted = false }
            Text {
                visible: !parent.text
                anchors.verticalCenter: parent.verticalCenter
                text: "Поиск"
                color: "#666666"
                font: parent.font
            }
        }
        Shape {
            anchors.right: parent.right
            anchors.rightMargin: 10 * av.uiScale
            anchors.verticalCenter: parent.verticalCenter
            width: 20; height: 20
            scale: av.uiScale
            ShapePath {
                strokeColor: "#000000"; strokeWidth: 1.8; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                PathSvg { path: "M8.5 3a5.5 5.5 0 1 1 0 11a5.5 5.5 0 1 1 0-11M12.5 12.5L18 18" }
            }
        }
    }

    Text {
        visible: av.toast !== ""
        x: 120 * av.uiScale
        y: 20 * av.uiScale
        text: av.toast
        color: Theme.dim
        font.family: Theme.font
        font.pixelSize: 20 * av.uiScale
    }

    GridView {
        id: grid
        anchors.fill: parent
        anchors.leftMargin: 120 * av.uiScale
        anchors.topMargin: 10 * av.uiScale
        flow: GridView.FlowTopToBottom
        cellWidth: (av.query && items.count < 3 ? 560 : 290) * av.uiScale
        cellHeight: 56 * av.uiScale
        model: items
        clip: false
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 2000
        rightMargin: 120 * av.uiScale

        WheelHandler {
            onWheel: (e) => {
                const d = Math.abs(e.angleDelta.x) > Math.abs(e.angleDelta.y) ? -e.angleDelta.x : -e.angleDelta.y
                grid.contentX = Math.max(0, Math.min(Math.max(0, grid.contentWidth + grid.rightMargin - grid.width), grid.contentX + d * 1.6 * av.uiScale))
            }
        }

        delegate: Item {
            id: cellItem
            required property string kind
            required property string appId
            required property string name
            required property string iconName
            required property string letter
            required property string payload
            required property int index
            width: grid.cellWidth
            height: grid.cellHeight

            Text {
                visible: cellItem.kind === "head"
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 6 * av.uiScale
                text: cellItem.letter.toLowerCase()
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: 30 * av.uiScale
            }

            Rectangle {
                visible: cellItem.kind !== "head"
                anchors.fill: parent
                anchors.rightMargin: 14 * av.uiScale
                anchors.topMargin: 3 * av.uiScale
                anchors.bottomMargin: 3 * av.uiScale
                readonly property bool marked: (av.selectedApp !== "" && av.selectedApp === cellItem.appId) || (av.query !== "" && cellItem.index === 0)
                color: marked ? Qt.rgba(1, 1, 1, 0.22) : (ma.containsMouse ? Qt.rgba(1, 1, 1, 0.1) : "transparent")
                border.width: marked ? 2 : 0
                border.color: Theme.fg

                Rectangle {
                    id: sq
                    x: 4 * av.uiScale
                    anchors.verticalCenter: parent.verticalCenter
                    width: 40 * av.uiScale; height: width
                    color: cellItem.kind === "app" ? Theme.tileColor({ type: "app", appId: cellItem.appId }) : Theme.accent
                    Image {
                        anchors.centerIn: parent
                        width: parent.width * 0.72; height: width
                        sourceSize: Qt.size(Math.ceil(width * 1.5), Math.ceil(width * 1.5))
                        source: cellItem.kind !== "head" ? Theme.iconUrl(cellItem.iconName) : ""
                        mipmap: true
                    }
                }
                Text {
                    anchors.left: sq.right
                    anchors.leftMargin: 12 * av.uiScale
                    anchors.right: parent.right
                    anchors.rightMargin: 6 * av.uiScale
                    anchors.verticalCenter: parent.verticalCenter
                    text: cellItem.name
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: 18 * av.uiScale
                    elide: Text.ElideRight
                }
                // отметка «закреплено»
                Rectangle {
                    visible: cellItem.kind === "app" && av.pinnedCheck(cellItem.appId)
                    anchors.right: parent.right; anchors.rightMargin: 6 * av.uiScale
                    anchors.verticalCenter: parent.verticalCenter
                    width: 5 * av.uiScale; height: width; radius: width / 2
                    color: Theme.dim
                }
                MouseArea {
                    id: ma
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: Qt.PointingHandCursor
                    onClicked: (m) => {
                        if (cellItem.kind !== "app") { av.execute(cellItem.index); return }
                        if (m.button === Qt.RightButton) av.contextRequested(cellItem.appId)
                        else if (av.selectedApp) av.contextRequested(cellItem.appId)
                        else av.launch(cellItem.appId)
                    }
                    onPressAndHold: if (cellItem.kind === "app") av.contextRequested(cellItem.appId)
                }
            }
        }
    }
}
