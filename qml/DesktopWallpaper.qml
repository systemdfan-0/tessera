import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Фон рабочего стола в сеансе Tessera (layer-shell LayerBackground на каждом экране):
// рисует те же обои, что и Персонализация, и открывает контекстное Metro-меню по правому клику.
Window {
    id: desktopWin
    property var targetScreen: null
    readonly property real uiScale: Shell.uiScale((targetScreen ? targetScreen.pixelDensity : Screen.pixelDensity) * 25.4,
                                                  height, Store.settings.uiScale || "auto")
    property bool menuShown: false
    property bool exitArmed: false
    property real menuX: 0
    property real menuY: 0
    readonly property real menuBottomMargin: (Theme.taskbar ? Math.round(Theme.taskbarBaseHeight * uiScale) : 0)
                                              + Math.round(Theme.taskbarGap * uiScale)

    function closeMenu() {
        menuShown = false
        exitArmed = false
        exitReset.stop()
    }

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

    // Фон не забирает фокус, но если он его потерял или поверх появилось окно —
    // контекстное меню больше не актуально.
    onActiveChanged: if (!active) desktopWin.closeMenu()

    Connections {
        target: Toplevels
        function onDataChanged() { desktopWin.closeMenu() }
        function onCountChanged() { desktopWin.closeMenu() }
    }

    Connections {
        target: Shell
        function onToggleRequested() { desktopWin.closeMenu() }
        function onShowRequested() { desktopWin.closeMenu() }
        function onSettingsRequested() { desktopWin.closeMenu() }
        function onCharmsRequested() { desktopWin.closeMenu() }
        function onSwitcherRequested() { desktopWin.closeMenu() }
        function onSearchRequested() { desktopWin.closeMenu() }
    }

    Timer {
        id: exitReset
        interval: 4000
        onTriggered: desktopWin.exitArmed = false
    }

    Shortcut {
        sequence: StandardKey.Cancel
        context: Qt.ApplicationShortcut
        enabled: desktopWin.menuShown
        onActivated: desktopWin.closeMenu()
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
                desktopWin.exitArmed = false
                exitReset.stop()
                desktopWin.menuX = Math.max(8, Math.min(m.x, desktopWin.width - ctxMenu.width - 8))
                desktopWin.menuY = Math.max(8, Math.min(m.y, desktopWin.height - ctxMenu.height - desktopWin.menuBottomMargin))
                desktopWin.menuShown = true
            } else {
                desktopWin.closeMenu()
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
        color: Theme.surface
        border.width: 1
        border.color: Theme.line

        // Клики по полям меню не должны «проваливаться» на фон и закрывать его.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onClicked: (m) => { m.accepted = true }
            onWheel: (w) => { w.accepted = true }
        }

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
                    { id: "pcsettings", text: "Параметры ПК" },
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
                        text: modelData.id === "exit" && desktopWin.exitArmed ? "Точно выйти?" : modelData.text
                        color: modelData.id === "exit" && desktopWin.exitArmed ? "#FFB3B3" : Theme.fg
                        font.family: Theme.font
                        font.pixelSize: Math.round(15 * desktopWin.uiScale)
                    }

                    MouseArea {
                        id: miMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            const act = modelData.id
                            if (act === "exit") {
                                // Завершение сеанса требует второго клика по тому же пункту.
                                if (!desktopWin.exitArmed) {
                                    desktopWin.exitArmed = true
                                    exitReset.restart()
                                    return
                                }
                                desktopWin.closeMenu()
                                InputSettings.exitSession()
                                return
                            }
                            desktopWin.closeMenu()
                            if (act === "start") Shell.show()
                            else if (act === "terminal") Launcher.openTerminal()
                            else if (act === "settings") Shell.openSettings()
                            else if (act === "pcsettings") Shell.openPcSettings()
                        }
                    }

                    Accessible.role: Accessible.MenuItem
                    Accessible.name: modelData.text
                }
            }
        }
    }
}
