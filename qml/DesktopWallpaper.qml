import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Фон рабочего стола в сеансе Tessera (layer-shell LayerBackground на каждом экране):
// рисует те же обои, что и Персонализация, и открывает контекстное Metro-меню по правому клику.
Window {
    id: desktopWin
    property var targetScreen: null
    readonly property real uiScale: Math.max(0.7, Math.min(1.6, height / 1080))
    property bool menuShown: false
    property real menuX: 0
    property real menuY: 0

    screen: targetScreen
    width: targetScreen && targetScreen.width > 0 ? targetScreen.width : (Screen.width > 0 ? Screen.width : 1920)
    height: targetScreen && targetScreen.height > 0 ? targetScreen.height : (Screen.height > 0 ? Screen.height : 1080)
    visible: false
    color: Theme.bg
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus

    Component.onCompleted: {
        Toplevels.configureWallpaperWindow(desktopWin, targetScreen)
        desktopWin.visible = true
    }

    Behavior on color { ColorAnimation { duration: 400 } }

    Rectangle {
        anchors.fill: parent
        color: Theme.bg
        Behavior on color { ColorAnimation { duration: 400 } }
    }

    Loader {
        anchors.fill: parent
        active: Theme.wallpaper !== "none"
        sourceComponent: Wallpaper {
            offset: 0
            uiScale: desktopWin.uiScale
            glowOn: false
            running: desktopWin.visible
        }
    }

    Backdrop {
        anchors.fill: parent
        offset: 0
        visible: Theme.pattern && Theme.wallpaper === "none"
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (m) => {
            if (m.button === Qt.RightButton) {
                desktopWin.menuX = Math.max(8, Math.min(m.x, desktopWin.width - ctxMenu.width - 8))
                desktopWin.menuY = Math.max(8, Math.min(m.y, desktopWin.height - ctxMenu.height - Math.round(52 * desktopWin.uiScale)))
                desktopWin.menuShown = true
            } else {
                desktopWin.menuShown = false
            }
        }
    }

    Rectangle {
        id: ctxMenu
        visible: desktopWin.menuShown
        x: desktopWin.menuX
        y: desktopWin.menuY
        width: Math.round(230 * desktopWin.uiScale)
        height: ctxCol.implicitHeight + Math.round(8 * desktopWin.uiScale)
        z: 50
        color: "#1F1F1F"
        border.width: 1
        border.color: "#3A3A3A"

        Column {
            id: ctxCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter

            Repeater {
                model: [
                    { id: "start", text: "Начальный экран" },
                    { id: "terminal", text: "Терминал" },
                    { id: "settings", text: "Персонализация" },
                    { id: "exit", text: "Завершить сеанс" }
                ]
                delegate: Rectangle {
                    required property var modelData
                    width: ctxCol.width
                    height: Math.round(36 * desktopWin.uiScale)
                    color: miMouse.containsMouse ? Theme.accent : "transparent"

                    Text {
                        x: Math.round(14 * desktopWin.uiScale)
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: Math.round(13 * desktopWin.uiScale)
                    }

                    MouseArea {
                        id: miMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            const act = modelData.id
                            desktopWin.menuShown = false
                            if (act === "start") Shell.show()
                            else if (act === "terminal") Launcher.openTerminal()
                            else if (act === "settings") Shell.openSettings()
                            else if (act === "exit") InputSettings.exitSession()
                        }
                    }

                    Accessible.role: Accessible.MenuItem
                    Accessible.name: modelData.text
                }
            }
        }
    }
}
