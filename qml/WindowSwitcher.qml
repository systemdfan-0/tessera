import QtQuick
import Tessera
import Tessera.Core

// Переключатель окон в стиле Windows 8 (tessera-shell switcher / Super+Tab):
// крупный полноэкранный оверлей с плитками открытых окон и выбором с клавиатуры.
FocusScope {
    id: sw
    property real uiScale: 1
    property bool shown: false
    property int selected: 0

    signal activated()
    signal closed()

    visible: shown
    focus: shown

    function open() {
        selected = Toplevels.count > 1 ? 1 : 0
        shown = true
        sw.forceActiveFocus()
    }

    function close() {
        if (!shown) return
        shown = false
        closed()
    }

    function moveSelection(delta) {
        const n = Toplevels.count
        if (n <= 0) { selected = 0; return }
        selected = ((selected + delta) % n + n) % n
        grid.positionViewAtIndex(selected, GridView.Contain)
    }

    function activateCurrent() {
        if (Toplevels.count > 0 && selected >= 0 && selected < Toplevels.count) {
            Toplevels.activate(selected)
            shown = false
            activated()
        } else {
            close()
        }
    }

    Connections {
        target: Toplevels
        function onCountChanged() {
            if (Toplevels.count <= 0) sw.selected = 0
            else if (sw.selected >= Toplevels.count) sw.selected = Toplevels.count - 1
        }
    }

    Keys.onPressed: (e) => {
        if (!sw.shown) return
        if (e.key === Qt.Key_Escape) {
            sw.close()
            e.accepted = true
        } else if (e.key === Qt.Key_Tab || e.key === Qt.Key_Right || e.key === Qt.Key_Down) {
            sw.moveSelection(1)
            e.accepted = true
        } else if (e.key === Qt.Key_Backtab || e.key === Qt.Key_Left || e.key === Qt.Key_Up) {
            sw.moveSelection(-1)
            e.accepted = true
        } else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) {
            sw.activateCurrent()
            e.accepted = true
        } else if (e.key === Qt.Key_Delete && Toplevels.count > 0) {
            Toplevels.close(sw.selected)
            e.accepted = true
        }
    }

    // Затемнённый фон
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.05, 0.06, 0.09, 0.90)
        MouseArea {
            anchors.fill: parent
            onClicked: sw.close()
        }
    }

    Column {
        anchors.fill: parent
        anchors.margins: Math.round(72 * sw.uiScale)
        spacing: Math.round(24 * sw.uiScale)

        // Заголовок
        Row {
            width: parent.width
            spacing: Math.round(18 * sw.uiScale)

            Text {
                text: "Открытые окна"
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(42 * sw.uiScale)
            }

            Text {
                anchors.baseline: parent.children[0].baseline
                text: Toplevels.count > 0 ? "(" + Toplevels.count + ")" : ""
                color: Theme.accent
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(28 * sw.uiScale)
            }
        }

        // Плитки окон
        Item {
            width: parent.width
            height: Math.max(120, parent.height - Math.round(120 * sw.uiScale))

            GridView {
                id: grid
                anchors.fill: parent
                visible: Toplevels.count > 0
                clip: true
                model: Toplevels
                cellWidth: Math.round(276 * sw.uiScale)
                cellHeight: Math.round(166 * sw.uiScale)

                delegate: Item {
                    id: cardWrap
                    required property int index
                    required property string title
                    required property string appId
                    required property string iconName
                    required property bool active
                    required property bool minimized

                    width: grid.cellWidth
                    height: grid.cellHeight

                    readonly property bool isSel: sw.selected === index

                    Rectangle {
                        id: card
                        anchors.fill: parent
                        anchors.margins: Math.round(8 * sw.uiScale)
                        color: isSel ? Qt.rgba(0.14, 0.16, 0.22, 0.96) : Qt.rgba(0.11, 0.12, 0.16, 0.88)
                        border.width: Math.max(1, Math.round((isSel ? 3 : 1) * sw.uiScale))
                        border.color: isSel ? Theme.accent : (cardMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.45) : Qt.rgba(1, 1, 1, 0.16))

                        // Верхняя акцентная плашка активного окна
                        Rectangle {
                            visible: cardWrap.active
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: Math.max(3, Math.round(4 * sw.uiScale))
                            color: Theme.accent
                        }

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onEntered: sw.selected = cardWrap.index
                            onClicked: {
                                sw.selected = cardWrap.index
                                sw.activateCurrent()
                            }
                        }

                        Image {
                            id: winIcon
                            x: Math.round(18 * sw.uiScale)
                            y: Math.round(22 * sw.uiScale)
                            width: Math.round(48 * sw.uiScale)
                            height: width
                            source: Theme.iconUrl(cardWrap.iconName)
                            sourceSize: Qt.size(Math.round(72 * sw.uiScale), Math.round(72 * sw.uiScale))
                            smooth: true
                            mipmap: true
                        }

                        // Статус окна
                        Text {
                            anchors.right: closeTileBtn.left
                            anchors.rightMargin: Math.round(8 * sw.uiScale)
                            anchors.verticalCenter: closeTileBtn.verticalCenter
                            visible: cardWrap.active || cardWrap.minimized
                            text: cardWrap.active ? "Активно" : "Свёрнуто"
                            color: cardWrap.active ? Theme.accent : Theme.dim
                            font.family: Theme.font
                            font.pixelSize: Math.round(11 * sw.uiScale)
                        }

                        // Кнопка закрытия окна
                        Rectangle {
                            id: closeTileBtn
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: Math.round(8 * sw.uiScale)
                            width: Math.round(26 * sw.uiScale)
                            height: width
                            color: closeTileMouse.containsMouse ? "#E81123" : "transparent"

                            Text {
                                anchors.centerIn: parent
                                text: "×"
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: Math.round(16 * sw.uiScale)
                            }

                            MouseArea {
                                id: closeTileMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: Toplevels.close(cardWrap.index)
                            }
                        }

                        Column {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: Math.round(16 * sw.uiScale)
                            spacing: Math.round(2 * sw.uiScale)

                            Text {
                                width: parent.width
                                text: cardWrap.title || cardWrap.appId || "Окно"
                                color: Theme.fg
                                font.family: Theme.font
                                font.weight: Font.DemiBold
                                font.pixelSize: Math.round(15 * sw.uiScale)
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                visible: text !== "" && text !== cardWrap.title
                                text: cardWrap.appId || ""
                                color: Theme.dim
                                font.family: Theme.font
                                font.pixelSize: Math.round(12 * sw.uiScale)
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Accessible.role: Accessible.Button
                    Accessible.name: cardWrap.title || cardWrap.appId
                }
            }

            Text {
                anchors.centerIn: parent
                visible: Toplevels.count === 0
                text: Toplevels.available ? "Нет открытых окон" : "Список окон доступен в Wayland-сеансе с поддержкой wlr-foreign-toplevel"
                color: Theme.dim
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(20 * sw.uiScale)
            }
        }

        // Подсказка управления внизу
        Text {
            text: "Tab / стрелки — выбор  ·  Enter — переключиться  ·  Del — закрыть окно  ·  Esc — отмена"
            color: Qt.rgba(1, 1, 1, 0.52)
            font.family: Theme.font
            font.pixelSize: Math.round(13 * sw.uiScale)
        }
    }

    Accessible.role: Accessible.Pane
    Accessible.name: "Переключатель окон"
}
