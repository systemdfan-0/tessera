import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Charms: чёрная полоса у правого края (подведите мышь к правому краю экрана),
// большие часы слева внизу и панель «Параметры» с быстрыми настройками.
Item {
    id: ch
    property real uiScale: 1
    property bool shown: false
    property bool panel: false
    signal search()
    signal home()
    signal personalize()
    signal pcSettings()
    signal wallpaper()

    function open() { shown = true; hideTimer.stop() }
    function close() { shown = false; panel = false }

    // горячая полоса у правого края
    MouseArea {
        anchors.right: parent.right
        width: 3; height: parent.height
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        onContainsMouseChanged: if (containsMouse) showTimer.restart(); else showTimer.stop()
    }
    Timer { id: showTimer; interval: 220; onTriggered: ch.open() }
    Timer { id: hideTimer; interval: 700; onTriggered: if (!ch.panel) ch.shown = false }

    // щелчок мимо — закрыть
    MouseArea {
        anchors.fill: parent
        visible: ch.shown
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: ch.close()
    }

    // часы и дата, как в Windows 8 при открытых Charms
    Rectangle {
        id: clock
        x: 48 * ch.uiScale
        y: parent.height - height - 60 * ch.uiScale
        width: clockRow.width + 48 * ch.uiScale
        height: 150 * ch.uiScale
        color: Qt.rgba(0, 0, 0, 0.85)
        opacity: ch.shown && !ch.panel ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        property date now: new Date()
        Timer { interval: 1000; running: clock.visible; repeat: true; triggeredOnStart: true; onTriggered: clock.now = new Date() }
        Row {
            id: clockRow
            x: 24 * ch.uiScale
            anchors.verticalCenter: parent.verticalCenter
            spacing: 22 * ch.uiScale
            Text {
                text: Qt.formatTime(clock.now, "H:mm")
                color: Theme.fg
                font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 96 * ch.uiScale
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                Text { text: clock.now.toLocaleDateString(Qt.locale(), "dddd"); color: Theme.fg; font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 28 * ch.uiScale }
                Text { text: clock.now.toLocaleDateString(Qt.locale(), "d MMMM"); color: Theme.fg; font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 28 * ch.uiScale }
            }
        }
    }

    // сама полоса
    Rectangle {
        id: bar
        width: 86 * ch.uiScale
        height: parent.height
        x: ch.shown && !ch.panel ? parent.width - width : parent.width
        visible: x < parent.width
        color: Theme.surface
        Behavior on x { NumberAnimation { duration: 260; easing.type: Theme.easeOut } }
        HoverHandler { id: barHover; onHoveredChanged: if (hovered) hideTimer.stop(); else hideTimer.restart() }
        MouseArea { anchors.fill: parent }

        Column {
            anchors.centerIn: parent
            spacing: 26 * ch.uiScale
            Repeater {
                model: [
                    { id: "search", text: "Поиск", path: "M10 4a6 6 0 1 0 0 12a6 6 0 1 0 0-12M14.5 14.5L20 20" },
                    { id: "wallpaper", text: "Обои", path: "M3 5h18v14H3zM3 16l5-5 4 4 3-3 6 6" },
                    { id: "home", text: "Пуск", path: "M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM13 13h7v7h-7z" },
                    { id: "personalize", text: "Персонали-\nзация", path: "M12 3a9 9 0 1 0 0 18c1 0 1.6-.8 1.2-1.7-.5-1 .2-2.3 1.4-2.3H17a4 4 0 0 0 4-4c0-5.5-4-10-9-10zM7.5 12.5v.1M9.5 8v.1M14.5 8v.1" },
                    { id: "settings", text: "Параметры", path: "M12 9a3 3 0 1 0 0 6a3 3 0 1 0 0-6M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1" }
                ]
                delegate: Item {
                    required property var modelData
                    width: bar.width
                    height: 62 * ch.uiScale
                    Rectangle { anchors.fill: parent; color: ca.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent" }
                    Shape {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 6 * ch.uiScale
                        width: 30 * ch.uiScale; height: width
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: Theme.fg; strokeWidth: 1.6; fillColor: "transparent"
                            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                            scale: Qt.size(30 * ch.uiScale / 24, 30 * ch.uiScale / 24)
                            PathSvg { path: modelData.path }
                        }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.text
                        color: Theme.fg
                        font.family: Theme.font; font.pixelSize: 13 * ch.uiScale
                        lineHeight: 0.9
                    }
                    MouseArea {
                        id: ca
                        anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            const id = modelData.id
                            if (id === "settings") { ch.panel = true; return }
                            ch.close()
                            if (id === "search") ch.search()
                            else if (id === "home") ch.home()
                            else if (id === "wallpaper") ch.wallpaper()
                            else if (id === "personalize") ch.personalize()
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.text.replace("-\n", "")
                }
            }
        }
    }

    QuickPanel {
        anchors.top: parent.top; anchors.bottom: parent.bottom
        width: Math.min(parent.width, 360 * ch.uiScale)
        x: ch.panel ? parent.width - width : parent.width
        visible: x < parent.width
        Behavior on x { NumberAnimation { duration: 320; easing.type: Theme.easeOut } }
        uiScale: ch.uiScale
        open: ch.panel
        onBack: ch.panel = false
        onPersonalize: { ch.close(); ch.personalize() }
        onPcSettings: { ch.close(); ch.pcSettings() }
    }
}
