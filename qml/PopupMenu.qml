import QtQuick
import Tessera

// Белое всплывающее меню, как контекстные меню Windows 8. Щелчок мимо — закрыть.
Item {
    id: pm
    property real uiScale: 1
    property var items: []          // [{ id, text }]
    property bool shown: false
    signal picked(string id)
    visible: shown
    z: 900

    function openAt(px, py, list) {
        items = list
        box.x = Math.max(8, Math.min(px, width - box.width - 8))
        box.y = Math.max(8, Math.min(py, height - box.height - 8))
        shown = true
    }
    function close() { shown = false }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: pm.close()
    }
    Rectangle {
        id: box
        width: 240 * pm.uiScale
        height: col.height + 12 * pm.uiScale
        color: "#FFFFFF"
        border.color: "#D0D0D0"
        Column {
            id: col
            y: 6 * pm.uiScale
            width: parent.width
            Repeater {
                model: pm.items
                delegate: Rectangle {
                    required property var modelData
                    width: col.width
                    height: 40 * pm.uiScale
                    color: mi.containsMouse ? "#E6E6E6" : "transparent"
                    Text {
                        x: 20 * pm.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text
                        color: "#000000"
                        font.family: Theme.font; font.pixelSize: 15 * pm.uiScale
                    }
                    MouseArea { id: mi; anchors.fill: parent; hoverEnabled: true; onClicked: { const id = modelData.id, p = pm; p.close(); p.picked(id) } }
                    Accessible.role: Accessible.MenuItem
                    Accessible.name: modelData.text
                }
            }
        }
    }
}
