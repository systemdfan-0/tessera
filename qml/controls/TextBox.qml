import QtQuick
import Tessera
import Tessera.Core

// Поле ввода «Плитка и край»: тёмный жёлоб, тонкая рамка и полоса акцента
// по нижнему краю, пока поле в фокусе.
Rectangle {
    id: box
    property real uiScale: 1
    property alias text: input.text
    property string placeholderText
    property int horizontalAlignment: TextInput.AlignLeft
    signal textEdited(string text)
    signal accepted()

    implicitWidth: 220 * uiScale
    width: implicitWidth
    height: 36 * uiScale
    color: Theme.well
    border.width: 1
    border.color: input.activeFocus ? Theme.accent : Theme.lineStrong
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: enabled
    clip: true

    Rectangle {
        visible: input.activeFocus
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.max(1, 2 * box.uiScale)
        color: Theme.accent
    }

    TextInput {
        id: input
        anchors.fill: parent
        anchors.leftMargin: 10 * box.uiScale
        anchors.rightMargin: 10 * box.uiScale
        verticalAlignment: TextInput.AlignVCenter
        horizontalAlignment: box.horizontalAlignment
        color: Theme.fg
        selectionColor: Theme.accent
        selectedTextColor: Theme.fg
        clip: true
        selectByMouse: true
        persistentSelection: true
        font.family: Theme.font
        font.pixelSize: 15 * box.uiScale
        onTextEdited: box.textEdited(text)
        onAccepted: box.accepted()
        Keys.onEscapePressed: (e) => { e.accepted = false } // Esc закрывает панель

        Text {
            visible: input.text === "" && !input.activeFocus
            anchors.fill: parent
            verticalAlignment: TextInput.AlignVCenter
            text: box.placeholderText
            color: Theme.muted
            elide: Text.ElideRight
            font: input.font
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: !input.activeFocus
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.IBeamCursor
        onClicked: input.forceActiveFocus()
    }

    Accessible.role: Accessible.EditableText
    Accessible.name: placeholderText
}
