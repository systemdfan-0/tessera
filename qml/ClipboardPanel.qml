import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// История буфера обмена: Metro-панель над панелью задач, справа снизу.
// Выбор записи делает её текущим выделением через data-control и закрывает панель.
Window {
    id: panel
    property real uiScale: 1
    property int currentIndex: -1
    readonly property int barHeight: Math.round(Theme.taskbarBaseHeight * uiScale)

    width: Math.round(430 * uiScale)
    height: Math.round(560 * uiScale)
    visible: false
    color: "transparent"
    title: "Буфер обмена"
    flags: Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint

    function bottomMargin() {
        return Theme.taskbar ? barHeight : 0
    }
    function applyLayerConfig() {
        Toplevels.configurePopoverWindow(panel, 0, bottomMargin())
    }
    function toggle() {
        if (visible) close()
        else open()
    }
    function open() {
        currentIndex = Clipboard.count > 0 ? 0 : -1
        applyLayerConfig()
        slideOut.stop()
        slideIn.stop()
        visible = true
        sheet.x = panel.width
        panel.requestActivate()
        slideIn.restart()
        keyHandler.forceActiveFocus()
    }
    function close() {
        if (!visible) return
        slideIn.stop()
        slideOut.restart()
    }
    function copyCurrent() {
        if (panel.currentIndex < 0 || panel.currentIndex >= Clipboard.count) return
        Clipboard.copyToSelection(panel.currentIndex)
        panel.close()
    }
    function move(delta) {
        if (Clipboard.count === 0) {
            panel.currentIndex = -1
            return
        }
        const next = Math.max(0, Math.min(Clipboard.count - 1, panel.currentIndex + delta))
        panel.currentIndex = next
        list.positionViewAtIndex(next, ListView.Contain)
    }

    Component.onCompleted: {
        applyLayerConfig()
    }
    onHeightChanged: if (visible) applyLayerConfig()
    onCurrentIndexChanged: if (currentIndex >= 0 && visible) list.positionViewAtIndex(currentIndex, ListView.Contain)
    onActiveChanged: if (!active && visible) closeTimer.restart()
    onVisibleChanged: if (!visible) currentIndex = -1

    Timer {
        id: closeTimer
        interval: 160
        repeat: false
        onTriggered: if (!panel.active && panel.visible) panel.close()
    }

    Connections {
        target: Clipboard
        function onCountChanged() {
            if (panel.currentIndex >= Clipboard.count)
                panel.currentIndex = Clipboard.count - 1
        }
    }

    Rectangle {
        id: sheet
        width: parent.width
        height: parent.height
        color: Theme.surface

        // Панель выезжает от правого края; внутренний край отмечен полосой акцента.
        Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: Theme.edgeLine; color: Theme.accent; z: 10 }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.line; z: 10 }

        Rectangle {
            id: header
            width: parent.width
            height: Math.round(62 * panel.uiScale)
            color: "transparent"

            Text {
                x: Math.round(20 * panel.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                text: "Буфер обмена"
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(24 * panel.uiScale)
            }

            Text {
                anchors.right: closeButton.left
                anchors.rightMargin: Math.round(14 * panel.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                visible: Clipboard.count > 0
                text: "Очистить всё"
                color: clearArea.containsMouse ? Theme.fg : Qt.rgba(1, 1, 1, 0.75)
                font.family: Theme.font
                font.pixelSize: Math.round(14 * panel.uiScale)
                font.underline: clearArea.containsMouse

                MouseArea {
                    id: clearArea
                    anchors.fill: parent
                    anchors.margins: Math.round(-6 * panel.uiScale)
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Clipboard.clearAll()
                }
            }

            Item {
                id: closeButton
                anchors.right: parent.right
                anchors.rightMargin: Math.round(12 * panel.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(30 * panel.uiScale)
                height: width

                Rectangle {
                    anchors.fill: parent
                    color: closeArea.containsMouse ? Qt.rgba(1, 1, 1, 0.16) : "transparent"
                }
                Text {
                    anchors.centerIn: parent
                    text: "×"
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: Math.round(19 * panel.uiScale)
                }
                MouseArea {
                    id: closeArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: panel.close()
                }
                Accessible.role: Accessible.Button
                Accessible.name: "Закрыть"
            }
        }

        ListView {
            id: list
            anchors.top: header.bottom
            anchors.topMargin: Math.round(10 * panel.uiScale)
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: footer.top
            anchors.leftMargin: Math.round(10 * panel.uiScale)
            anchors.rightMargin: Math.round(10 * panel.uiScale)
            clip: true
            spacing: Math.round(6 * panel.uiScale)
            model: Clipboard
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                id: card
                required property int index
                required property string kind
                required property string text
                required property string imageUrl
                required property bool pinned

                width: list.width
                height: kind === "image"
                        ? Math.round(112 * panel.uiScale)
                        : Math.max(Math.round(58 * panel.uiScale), preview.implicitHeight + Math.round(20 * panel.uiScale))
                color: panel.currentIndex === index ? Qt.rgba(1, 1, 1, 0.17) : Qt.rgba(1, 1, 1, 0.06)
                border.width: panel.currentIndex === index ? Math.round(2 * panel.uiScale) : 0
                border.color: Theme.accent

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        panel.currentIndex = card.index
                        panel.copyCurrent()
                    }
                }

                Text {
                    id: preview
                    anchors.left: parent.left
                    anchors.leftMargin: Math.round(12 * panel.uiScale)
                    anchors.top: parent.top
                    anchors.topMargin: Math.round(9 * panel.uiScale)
                    anchors.right: actions.left
                    anchors.rightMargin: Math.round(8 * panel.uiScale)
                    visible: card.kind !== "image"
                    text: card.text
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: Math.round(15 * panel.uiScale)
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }

                Image {
                    anchors.left: parent.left
                    anchors.leftMargin: Math.round(12 * panel.uiScale)
                    anchors.top: parent.top
                    anchors.topMargin: Math.round(8 * panel.uiScale)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Math.round(8 * panel.uiScale)
                    anchors.right: actions.left
                    anchors.rightMargin: Math.round(8 * panel.uiScale)
                    visible: card.kind === "image"
                    source: card.kind === "image" ? card.imageUrl : ""
                    fillMode: Image.PreserveAspectFit
                    sourceSize: Qt.size(Math.round(280 * panel.uiScale), Math.round(96 * panel.uiScale))
                    smooth: true
                    mipmap: true
                }

                Column {
                    id: actions
                    anchors.right: parent.right
                    anchors.rightMargin: Math.round(8 * panel.uiScale)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Math.round(4 * panel.uiScale)

                    Rectangle {
                        width: Math.round(84 * panel.uiScale)
                        height: Math.round(24 * panel.uiScale)
                        color: card.pinned ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                                           : (pinArea.containsMouse ? Qt.rgba(1, 1, 1, 0.15) : "transparent")
                        border.width: 1
                        border.color: card.pinned ? Theme.accent : Qt.rgba(1, 1, 1, 0.35)

                        Text {
                            anchors.centerIn: parent
                            text: card.pinned ? "Открепить" : "Закрепить"
                            color: Theme.fg
                            font.family: Theme.font
                            font.pixelSize: Math.round(12 * panel.uiScale)
                        }
                        MouseArea {
                            id: pinArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                panel.currentIndex = card.index
                                Clipboard.togglePin(card.index)
                            }
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: card.pinned ? "Открепить" : "Закрепить"
                    }

                    Rectangle {
                        width: Math.round(84 * panel.uiScale)
                        height: Math.round(24 * panel.uiScale)
                        color: deleteArea.containsMouse ? Qt.rgba(1, 1, 1, 0.15) : "transparent"
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.35)

                        Text {
                            anchors.centerIn: parent
                            text: "Удалить"
                            color: Theme.fg
                            font.family: Theme.font
                            font.pixelSize: Math.round(12 * panel.uiScale)
                        }
                        MouseArea {
                            id: deleteArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                panel.currentIndex = card.index
                                Clipboard.removeAt(card.index)
                            }
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: "Удалить"
                    }
                }

                Accessible.role: Accessible.ListItem
                Accessible.name: card.kind === "image" ? "Картинка" : card.text
            }

            Text {
                anchors.centerIn: parent
                width: parent.width - Math.round(40 * panel.uiScale)
                visible: Clipboard.count === 0
                horizontalAlignment: Text.AlignHCenter
                text: Clipboard.enabled
                      ? "История пуста\nСкопируйте текст или картинку — запись появится здесь"
                      : "История буфера обмена выключена\nВключите её в разделе «Буфер обмена» настроек"
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(15 * panel.uiScale)
                lineHeight: 1.35
            }
        }

        Rectangle {
            id: footer
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Math.round(48 * panel.uiScale)
            color: Theme.surfaceRaised

            Text {
                anchors.left: parent.left
                anchors.leftMargin: Math.round(12 * panel.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                text: Clipboard.count > 0
                      ? Clipboard.count + " " + (Clipboard.count === 1 ? "запись" : (Clipboard.count < 5 ? "записи" : "записей"))
                      : "Нет записей"
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(13 * panel.uiScale)
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: Math.round(12 * panel.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                text: "↑↓ · Enter · Delete · Esc"
                color: Qt.rgba(1, 1, 1, 0.45)
                font.family: Theme.font
                font.pixelSize: Math.round(13 * panel.uiScale)
            }
        }
    }

    NumberAnimation {
        id: slideIn
        target: sheet
        property: "x"
        from: panel.width
        to: 0
        duration: 240
        easing.type: Theme.easeOut
    }
    NumberAnimation {
        id: slideOut
        target: sheet
        property: "x"
        to: panel.width
        duration: 170
        easing.type: Theme.easeIn
        onFinished: {
            if (sheet.x >= panel.width - 1) {
                panel.visible = false
                panel.currentIndex = -1
            }
        }
    }

    Item {
        id: keyHandler
        anchors.fill: parent
        focus: true

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Escape) {
                panel.close()
                event.accepted = true
            } else if (event.key === Qt.Key_Down) {
                panel.move(1)
                event.accepted = true
            } else if (event.key === Qt.Key_Up) {
                panel.move(-1)
                event.accepted = true
            } else if (event.key === Qt.Key_Home) {
                panel.currentIndex = Clipboard.count > 0 ? 0 : -1
                event.accepted = true
            } else if (event.key === Qt.Key_End) {
                panel.currentIndex = Clipboard.count - 1
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                panel.copyCurrent()
                event.accepted = true
            } else if (event.key === Qt.Key_Delete) {
                if (panel.currentIndex >= 0) Clipboard.removeAt(panel.currentIndex)
                event.accepted = true
            }
        }
    }
}
