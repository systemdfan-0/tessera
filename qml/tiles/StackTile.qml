import QtQuick
import Tessera
import Tessera.Core

// Плитка-папка: внутри мини-плитки первых приложений, как в Windows Phone 8.1
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    readonly property var items: (tile.tiles || []).slice(0, wide ? 8 : 4)
    readonly property bool wide: tile.size === "wide"
    readonly property real pad: 8 * uiScale
    readonly property real gap: 4 * uiScale
    readonly property int cols: wide ? 4 : 2
    readonly property real mini: (Math.min(width - 2 * pad, (wide ? width : height) - 2 * pad - 18 * uiScale) - (cols - 1) * gap) / cols

    Grid {
        x: t.pad; y: t.pad
        columns: t.cols
        spacing: t.gap
        Repeater {
            model: t.items
            delegate: Rectangle {
                required property var modelData
                width: t.mini; height: Math.min(t.mini, (t.height - 2 * t.pad - 18 * t.uiScale - t.gap) / 2)
                color: Theme.tileColor(modelData)
                Image {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height) * 0.62; height: width
                    sourceSize: Qt.size(64, 64)
                    source: Theme.iconUrl(Apps.get(modelData.appId).iconName)
                    mipmap: true
                }
            }
        }
    }
    Text {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        anchors.right: parent.right; anchors.rightMargin: 9 * t.uiScale
        text: (t.tile.title || "Папка") + "  " + (t.tile.tiles || []).length
        color: Theme.fg
        elide: Text.ElideRight
        font.family: Theme.font; font.pixelSize: 13 * t.uiScale
    }
}
