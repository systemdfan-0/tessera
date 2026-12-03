import QtQuick
import Tessera
import Tessera.Core

// Открытая папка: полоса под плиткой с приложениями внутри
Item {
    id: sp
    property real uiScale: 1
    property var stack: null          // данные плитки-папки
    property rect from: Qt.rect(0, 0, 0, 0)
    property string menuKey: ""
    readonly property bool shown: stack !== null
    signal launch(string appId, rect r)
    signal takeOut(string stackKey, string tileKey)
    signal rename(string stackKey, string title)
    signal closed()

    function open(st, r) { stack = st; from = r; menuKey = ""; band.h = 0; openAnim.restart() }
    function close() { if (!stack) return; titleInput.focus = false; closeAnim.restart() }

    visible: shown
    anchors.fill: parent

    // щелчок мимо закрывает
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.LeftButton | Qt.RightButton; onClicked: sp.close() }

    readonly property real cell: 150 * uiScale
    readonly property real fullH: 66 * uiScale + cell + 30 * uiScale
    readonly property bool below: from.y + from.height + fullH + 20 * uiScale < height

    Rectangle {
        id: band
        property real h: 0
        x: 0
        width: sp.width
        y: sp.below ? sp.from.y + sp.from.height + 10 * sp.uiScale : sp.from.y - 10 * sp.uiScale - h
        height: h
        clip: true
        color: Qt.lighter(Theme.bg, 1.9)
        MouseArea { anchors.fill: parent; onClicked: sp.menuKey = "" }

        TextInput {
            id: titleInput
            x: 120 * sp.uiScale
            y: 18 * sp.uiScale
            width: 500 * sp.uiScale
            text: sp.stack ? (sp.stack.title || "") : ""
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 26 * sp.uiScale
            selectByMouse: true
            onEditingFinished: if (sp.stack && text !== (sp.stack.title || "")) sp.rename(sp.stack.key, text)
            Text { visible: !parent.text && !parent.activeFocus; text: "Назовите папку"; color: Theme.dim; font: parent.font }
        }

        Flickable {
            x: 120 * sp.uiScale
            y: 66 * sp.uiScale
            width: sp.width - x - 60 * sp.uiScale
            height: sp.cell
            contentWidth: row.width
            flickableDirection: Flickable.HorizontalFlick
            clip: true
            Row {
                id: row
                spacing: 8 * sp.uiScale
                Repeater {
                    model: sp.stack ? sp.stack.tiles : []
                    delegate: Rectangle {
                        id: it
                        required property var modelData
                        required property int index
                        width: sp.cell; height: sp.cell
                        color: Theme.tileColor(modelData)
                        opacity: 0
                        scale: 0.8
                        Component.onCompleted: appear.start()
                        SequentialAnimation {
                            id: appear
                            PauseAnimation { duration: 80 + it.index * 40 }
                            ParallelAnimation {
                                NumberAnimation { target: it; property: "opacity"; to: 1; duration: 220 }
                                NumberAnimation { target: it; property: "scale"; to: 1; duration: 380; easing.type: Easing.OutBack }
                            }
                        }
                        AppTile { anchors.fill: parent; tile: it.modelData; uiScale: sp.uiScale }
                        Rectangle { anchors.fill: parent; color: "transparent"; border.width: 2; border.color: Qt.rgba(1, 1, 1, im.containsMouse ? 0.45 : 0) }
                        MouseArea {
                            id: im
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: Qt.PointingHandCursor
                            onClicked: (m) => {
                                if (m.button === Qt.RightButton) { sp.menuKey = it.modelData.key; menu.x = it.mapToItem(band, 0, 0).x; return }
                                const p = it.mapToItem(null, 0, 0)
                                sp.launch(it.modelData.appId, Qt.rect(p.x, p.y, it.width, it.height))
                            }
                            onPressAndHold: { sp.menuKey = it.modelData.key; menu.x = it.mapToItem(band, 0, 0).x }
                        }
                    }
                }
            }
        }
        // меню «Вынуть из папки»
        Rectangle {
            id: menu
            visible: sp.menuKey !== ""
            y: 66 * sp.uiScale + sp.cell - 46 * sp.uiScale
            width: 210 * sp.uiScale; height: 42 * sp.uiScale
            color: "#FFFFFF"
            Text {
                x: 16 * sp.uiScale; anchors.verticalCenter: parent.verticalCenter
                text: "Вынуть из папки"; color: "#000000"
                font.family: Theme.font; font.pixelSize: 15 * sp.uiScale
            }
            MouseArea {
                anchors.fill: parent
                onClicked: { const k = sp.menuKey; sp.menuKey = ""; sp.takeOut(sp.stack.key, k) }
            }
        }
    }
    // указатель на папку
    Rectangle {
        visible: band.h > 12
        width: 18 * sp.uiScale; height: width
        rotation: 45
        color: band.color
        x: sp.from.x + sp.from.width / 2 - width / 2
        y: sp.below ? band.y - height / 2 : band.y + band.h - height / 2
    }

    NumberAnimation { id: openAnim; target: band; property: "h"; to: sp.fullH; duration: 380; easing.type: Easing.OutQuint }
    SequentialAnimation {
        id: closeAnim
        NumberAnimation { target: band; property: "h"; to: 0; duration: 220; easing.type: Easing.InCubic }
        ScriptAction { script: { sp.stack = null; sp.closed() } }
    }
}
