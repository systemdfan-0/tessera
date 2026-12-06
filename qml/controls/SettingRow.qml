import QtQuick
import Tessera
import Tessera.Core

// Строка настройки: название и пояснение слева, элемент управления справа.
// Элемент кладётся внутрь: SettingRow { title: "..."; Toggle { ... } }
Item {
    id: row
    property real uiScale: 1
    property string title
    property string description
    default property alias control: slot.data
    width: parent ? parent.width : 300
    height: Math.max(64 * uiScale, texts.implicitHeight + 24 * uiScale, slot.childrenRect.height + 24 * uiScale)

    Rectangle {
        visible: row.y > 0
        width: parent.width; height: 1
        color: Theme.line
    }
    Column {
        id: texts
        anchors.left: parent.left
        anchors.leftMargin: 20 * row.uiScale
        anchors.right: slot.left
        anchors.rightMargin: 20 * row.uiScale
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2 * row.uiScale
        Text {
            width: parent.width
            text: row.title
            wrapMode: Text.WordWrap
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 15 * row.uiScale
        }
        Text {
            visible: row.description !== ""
            width: parent.width
            text: row.description
            wrapMode: Text.WordWrap
            color: Theme.dim
            font.family: Theme.font; font.pixelSize: 13 * row.uiScale
        }
    }
    Item {
        id: slot
        anchors.right: parent.right
        anchors.rightMargin: 20 * row.uiScale
        anchors.verticalCenter: parent.verticalCenter
        width: childrenRect.width
        height: childrenRect.height
    }
}
