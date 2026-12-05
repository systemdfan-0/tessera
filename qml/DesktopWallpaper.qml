import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Фон рабочего стола в сеансе Tessera (layer-shell LayerBackground на каждом экране):
// рисует те же обои, что и Персонализация (картинка, пиксель-арт, живой ASCII или цвет Theme.bg).
Window {
    id: desktopWin
    property var targetScreen: null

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
            uiScale: Math.max(0.7, Math.min(1.6, desktopWin.height / 1080))
            glowOn: false
            running: desktopWin.visible
        }
    }

    Backdrop {
        anchors.fill: parent
        offset: 0
        visible: Theme.pattern && Theme.wallpaper === "none"
    }
}
