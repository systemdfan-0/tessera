import QtQuick
import Tessera
import Tessera.Core

// Выпадающий список: поле с текущим значением, список открывается поверх окна.
Rectangle {
    id: dd
    property real uiScale: 1
    property var options: []      // [{ id, name }]
    property string value
    signal picked(string id)

    readonly property string currentName: {
        for (let i = 0; i < options.length; ++i) if (options[i].id === value) return options[i].name
        return value
    }
    property bool open: false

    implicitWidth: 240 * uiScale
    width: implicitWidth
    height: 36 * uiScale
    color: ma.containsMouse || open ? Theme.surfaceHover : Theme.surfaceRaised
    border.width: 1
    border.color: open || activeFocus ? Theme.accent : Theme.lineStrong
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled

    function indexOfValue() {
        for (let i = 0; i < options.length; ++i) if (options[i].id === value) return i
        return -1
    }
    Keys.onSpacePressed: open = !open
    Keys.onReturnPressed: open = !open
    Keys.onEscapePressed: (e) => { if (open) { open = false; e.accepted = true } else e.accepted = false }
    Keys.onUpPressed: { const i = indexOfValue(); if (i > 0) picked(options[i - 1].id) }
    Keys.onDownPressed: { const i = indexOfValue(); if (i < options.length - 1) picked(options[i + 1].id) }

    Text {
        anchors.left: parent.left; anchors.leftMargin: 12 * dd.uiScale
        anchors.right: chevron.left; anchors.rightMargin: 8 * dd.uiScale
        anchors.verticalCenter: parent.verticalCenter
        text: dd.currentName
        elide: Text.ElideRight
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 15 * dd.uiScale
    }
    Canvas {
        id: chevron
        anchors.right: parent.right; anchors.rightMargin: 12 * dd.uiScale
        anchors.verticalCenter: parent.verticalCenter
        width: 10 * dd.uiScale; height: 6 * dd.uiScale
        onPaint: {
            const c = getContext("2d"); c.reset()
            c.strokeStyle = "white"; c.lineWidth = 1.5
            c.beginPath(); c.moveTo(0.5, 0.5); c.lineTo(width / 2, height - 0.5); c.lineTo(width - 0.5, 0.5); c.stroke()
        }
    }
    MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { dd.forceActiveFocus(); dd.open = !dd.open } }

    // Список кладём в корень окна, чтобы его не обрезал Flickable страницы.
    Item {
        id: layer
        parent: dd.open && dd.Window.window ? dd.Window.window.contentItem : dd
        anchors.fill: parent
        visible: dd.open
        z: 1000
        MouseArea { anchors.fill: parent; onClicked: dd.open = false }
        Rectangle {
            id: list
            readonly property point origin: dd.open ? dd.mapToItem(layer, 0, dd.height) : Qt.point(0, 0)
            readonly property real wanted: Math.min(dd.options.length * 40 * dd.uiScale, 360 * dd.uiScale)
            x: origin.x
            y: origin.y + wanted > layer.height ? origin.y - dd.height - wanted : origin.y
            width: dd.width
            height: wanted
            color: Theme.surfaceRaised
            border.width: 1
            border.color: Theme.lineStrong
            clip: true
            ListView {
                anchors.fill: parent; anchors.margins: 1
                model: dd.options
                boundsBehavior: Flickable.StopAtBounds
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool on: modelData.id === dd.value
                    width: ListView.view.width
                    height: 40 * dd.uiScale
                    color: im.containsMouse ? Theme.surfaceHover : "transparent"
                    Rectangle { visible: parent.on; width: 3 * dd.uiScale; height: parent.height; color: Theme.accent }
                    Text {
                        x: 14 * dd.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 24 * dd.uiScale
                        elide: Text.ElideRight
                        text: modelData.name
                        color: Theme.fg
                        font.family: Theme.font; font.pixelSize: 15 * dd.uiScale
                        font.weight: parent.on ? Font.Medium : Font.Normal
                    }
                    MouseArea { id: im; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { dd.picked(modelData.id); dd.open = false } }
                }
            }
        }
    }
    Accessible.role: Accessible.ComboBox
    Accessible.name: dd.currentName
}
