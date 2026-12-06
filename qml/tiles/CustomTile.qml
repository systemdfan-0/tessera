import QtQuick
import Tessera
import Tessera.Core

// Плитка без приложения: ссылка, файл/папка или команда оболочки.
// Внешний вид повторяет плитку приложения: значок по центру и подпись снизу.
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    readonly property bool small: tile.size === "small"
    readonly property string action: tile.action || "url"
    readonly property string defaultIcon: action === "path" ? "folder"
                                           : action === "command" ? "utilities-terminal"
                                           : "web-browser"
    readonly property string iconName: tile.icon || defaultIcon
    readonly property string label: tile.title || tile.target
                                     || (action === "path" ? "Файл или папка"
                                         : action === "command" ? "Команда" : "Ссылка")

    Image {
        // Со своей картинкой стандартный значок не рисуем — только явно выбранный.
        visible: !t.tile.image || !!t.tile.icon
        anchors.centerIn: parent
        anchors.verticalCenterOffset: t.small ? 0 : -t.height * 0.06
        readonly property real s: t.small ? t.height * 0.62 : Math.min(t.height * 0.46, 76 * t.uiScale)
        width: s; height: s
        sourceSize: Qt.size(Math.ceil(s * 1.5), Math.ceil(s * 1.5))
        source: Theme.iconSource(t.iconName)
        smooth: true
        mipmap: true
    }
    Text {
        visible: !t.small
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.rightMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        text: t.label
        color: Theme.fg
        elide: Text.ElideRight
        font.family: Theme.font
        font.pixelSize: 15 * t.uiScale
    }
}
