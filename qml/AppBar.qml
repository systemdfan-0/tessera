import QtQuick
import Tessera
import Tessera.Core

// Панель команд снизу, как app bar в Windows 8
Rectangle {
    id: bar
    property real uiScale: 1
    property bool shown: false
    property var commands: []
    property var openMenu: null
    signal command(string id)

    readonly property var glyphs: ({
        pin: "M9 3h6l-1 2v5l3 3v1H7v-1l3-3V5zM12 14v7",
        unpin: "M9 3h6l-1 2v5l3 3v1H7v-1l3-3V5zM12 14v7M4 4l16 16",
        resize: "M4 10V4h6M20 14v6h-6M4 4l6 6M20 20l-6-6",
        live: "M5 15a7 7 0 0 1 14 0M8.5 15a3.5 3.5 0 0 1 7 0M12 15v.1",
        check: "M5 12.5l4.5 4.5L19 7.5",
        open: "M14 4h6v6M20 4l-9 9M18 14v6H4V6h6",
        add: "M12 5v14M5 12h14",
        photos: "M4 5h16v14H4zM4 16l5-5 3 3 3-3 5 5M9 9h.01",
        reset: "M5 12a7 7 0 1 0 2-5M5 4v4h4",
        edit: "M4 20h4L20 8l-4-4L4 16zM13 7l4 4"
    })

    height: 100 * uiScale
    color: Theme.surface
    y: shown ? parent.height - height : parent.height
    visible: y < parent.height
    Behavior on y { NumberAnimation { duration: 300; easing.type: Theme.easeOut } }
    onShownChanged: openMenu = null

    MouseArea { anchors.fill: parent } // не пропускаем щелчки на плитки

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 40 * bar.uiScale
        anchors.verticalCenter: parent.verticalCenter
        spacing: 26 * bar.uiScale
        Repeater {
            model: bar.commands.filter(c => !c.right)
            delegate: RoundButton {
                required property var modelData
                size: 40 * bar.uiScale
                glyph: bar.glyphs[modelData.glyph] || ""
                label: modelData.text
                onClicked: {
                    if (modelData.menu) bar.openMenu = bar.openMenu === modelData ? null : { items: modelData.menu, x: mapToItem(bar, 0, 0).x }
                    else bar.command(modelData.id)
                }
            }
        }
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 40 * bar.uiScale
        anchors.verticalCenter: parent.verticalCenter
        spacing: 26 * bar.uiScale
        Repeater {
            model: bar.commands.filter(c => c.right)
            delegate: RoundButton {
                required property var modelData
                size: 40 * bar.uiScale
                glyph: bar.glyphs[modelData.glyph] || ""
                label: modelData.text
                onClicked: bar.command(modelData.id)
            }
        }
    }

    // Всплывающее меню (белое, как в Windows 8)
    Rectangle {
        visible: bar.openMenu !== null
        x: bar.openMenu ? bar.openMenu.x : 0
        y: -height - 6 * bar.uiScale
        width: 220 * bar.uiScale
        height: menuCol.height + 12 * bar.uiScale
        color: "#FFFFFF"
        border.color: "#D0D0D0"
        Column {
            id: menuCol
            y: 6 * bar.uiScale
            width: parent.width
            Repeater {
                model: bar.openMenu ? bar.openMenu.items : []
                delegate: Rectangle {
                    required property var modelData
                    width: menuCol.width
                    height: 40 * bar.uiScale
                    color: mi.containsMouse ? "#E6E6E6" : "transparent"
                    Text {
                        x: 34 * bar.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text
                        color: "#000000"
                        font.family: Theme.font; font.pixelSize: 17 * bar.uiScale
                    }
                    Text {
                        visible: modelData.checked === true
                        x: 12 * bar.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        text: "✓"; color: "#000000"
                        font.pixelSize: 17 * bar.uiScale
                    }
                    MouseArea { id: mi; anchors.fill: parent; hoverEnabled: true; onClicked: { const id = modelData.id, b = bar; b.openMenu = null; b.command(id) } }
                }
            }
        }
    }
}
