import QtQuick
import QtQuick.Dialogs
import Tessera
import Tessera.Core
import "controls"

// Быстрая панель «Персонализация»: только акцент, обои и несколько переключателей.
// Все глубокие настройки перенесены в полноэкранные «Параметры ПК».
Rectangle {
    id: pane
    property real uiScale: 1
    signal close()
    signal playSound(string name)
    signal openPcSettings(string category, string reveal)

    function showWeather() { openPcSettings("personalization", "weather") }
    function showWallpaper() { openPcSettings("personalization", "wallpaper") }

    color: Theme.surface

    MouseArea { anchors.fill: parent }
    // Внутренний край боковой панели — полоса акцента («Плитка и край»).
    Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: Theme.edgeLine; color: Theme.accent; z: 100 }

    FileDialog {
        id: pickImage
        title: "Картинка для обоев"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: Theme.useImage(selectedFile.toString())
    }

    // Шапка в цвет акцента
    Rectangle {
        id: head
        width: parent.width
        height: 86 * pane.uiScale
        color: Theme.accent
        Behavior on color { ColorAnimation { duration: 300 } }
        RoundButton {
            x: 22 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            size: 32 * pane.uiScale
            glyph: "M14 6l-6 6 6 6"
            accessibleName: "Назад"
            onClicked: pane.close()
        }
        Text {
            x: 72 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            text: "Персонализация"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Light
            font.pixelSize: 28 * pane.uiScale
        }
    }

    Flickable {
        id: scroller
        anchors.top: head.bottom
        anchors.bottom: quickLink.top
        anchors.left: parent.left
        anchors.right: parent.right
        contentHeight: body.height + 32 * pane.uiScale
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            x: 28 * pane.uiScale
            width: parent.width - 56 * pane.uiScale
            topPadding: 8 * pane.uiScale

            Heading { text: "Цвет акцента" }
            Grid {
                columns: 5
                spacing: 8 * pane.uiScale
                Repeater {
                    model: Theme.accents
                    delegate: Rectangle {
                        required property var modelData
                        width: (body.width - 32 * pane.uiScale) / 5
                        height: width
                        color: modelData.c
                        border.width: Qt.colorEqual(Theme.accent, modelData.c) ? 3 * pane.uiScale : 0
                        border.color: Theme.fg
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("accent", modelData.c) }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.name
                    }
                }
            }
            Text {
                topPadding: 8 * pane.uiScale
                text: (Theme.accents.find(a => Qt.colorEqual(a.c, Theme.accent)) || { name: "" }).name
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: 15 * pane.uiScale
            }

            Heading { text: "Обои" }
            Row {
                width: body.width
                spacing: 10 * pane.uiScale
                Rectangle {
                    width: 112 * pane.uiScale
                    height: width * 9 / 16
                    color: "#000000"
                    clip: true
                    Image {
                        anchors.fill: parent
                        visible: Theme.wallpaper === "image" && Theme.wallpaperImage !== ""
                        source: Theme.wallpaperImage ? "file://" + Theme.wallpaperImage : ""
                        sourceSize.width: 224
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }
                    Image {
                        anchors.fill: parent
                        visible: Theme.wallpaper === "pixel"
                        source: "image://pixelart/" + Theme.pixelScene + "/" + Theme.pixelSeed + "?accent=" + encodeURIComponent(Theme.accent)
                        sourceSize: Qt.size(224, 126)
                        smooth: false
                        asynchronous: true
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: Theme.wallpaper === "none" || Theme.wallpaper === "ascii"
                        text: Theme.wallpaper === "ascii" ? "ASCII" : "Нет"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: 15 * pane.uiScale
                    }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8 * pane.uiScale
                    MetroButton {
                        uiScale: pane.uiScale
                        text: "Выбрать картинку…"
                        onClicked: pickImage.open()
                    }
                    MetroButton {
                        uiScale: pane.uiScale
                        text: "Все обои…"
                        onClicked: pane.openPcSettings("personalization", "wallpaper")
                    }
                }
            }

            Heading { text: "Быстро" }
            Toggle {
                uiScale: pane.uiScale
                text: "Звуки интерфейса"
                checked: Store.settings.sounds !== false
                onToggled: (v) => Store.set("sounds", v)
            }
            Toggle {
                uiScale: pane.uiScale
                text: "Снег"
                checked: Theme.snow
                onToggled: (v) => Store.set("snow", v ? "always" : "off")
            }
            Toggle {
                uiScale: pane.uiScale
                text: "Панель задач (в сеансе Tessera)"
                checked: Theme.taskbar
                onToggled: (v) => Store.set("taskbar", v)
            }
            Toggle {
                uiScale: pane.uiScale
                text: "Экран ожидания при простое"
                checked: Theme.glanceEnabled
                onToggled: (v) => Store.set("glanceEnabled", v)
            }
        }
    }

    // Ссылка внизу правой панели
    Rectangle {
        id: quickLink
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 62 * pane.uiScale
        color: ma.containsMouse ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.05)
        Rectangle { anchors.top: parent.top; width: parent.width; height: 1 * pane.uiScale; color: Theme.faint }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 28 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            text: "Параметры ПК"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.DemiBold
            font.pixelSize: 18 * pane.uiScale
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 28 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            text: "›"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 26 * pane.uiScale
        }
        MouseArea {
            id: ma
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: pane.openPcSettings("personalization", "")
        }
        Accessible.role: Accessible.Button
        Accessible.name: "Параметры ПК"
    }
}
