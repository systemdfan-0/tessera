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

    // Шапка в стиле остальных панелей.
    Rectangle {
        id: head
        width: parent.width
        height: Math.round(56 * pane.uiScale)
        color: Theme.surface
        GlyphButton {
            x: Math.round(12 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            uiScale: pane.uiScale
            glyph: "‹"
            accessibleName: "Назад"
            onClicked: pane.close()
        }
        Text {
            x: Math.round(58 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            text: "Персонализация"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Light
            font.pixelSize: Math.round(20 * pane.uiScale)
        }
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: 1
            color: Theme.line
        }
    }

    Flickable {
        id: scroller
        anchors.top: head.bottom
        anchors.bottom: quickLink.top
        anchors.left: parent.left
        anchors.right: parent.right
        contentHeight: body.height + Math.round(32 * pane.uiScale)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            x: Math.round(16 * pane.uiScale)
            width: parent.width - Math.round(32 * pane.uiScale)
            topPadding: Math.round(4 * pane.uiScale)
            spacing: 0

            Heading { uiScale: pane.uiScale; text: "Цвет акцента" }
            SettingsCard {
                uiScale: pane.uiScale
                Item {
                    width: parent.width
                    height: accentCol.height + Math.round(32 * pane.uiScale)
                    Column {
                        id: accentCol
                        x: Math.round(16 * pane.uiScale)
                        y: Math.round(16 * pane.uiScale)
                        width: parent.width - Math.round(32 * pane.uiScale)
                        spacing: Math.round(8 * pane.uiScale)
                        Grid {
                            width: parent.width
                            columns: 5
                            spacing: Math.round(8 * pane.uiScale)
                            Repeater {
                                model: Theme.accents
                                delegate: Rectangle {
                                    required property var modelData
                                    width: (accentCol.width - 4 * accentCol.spacing) / 5
                                    height: width
                                    color: modelData.c
                                    border.width: Qt.colorEqual(Theme.accent, modelData.c) ? Math.round(3 * pane.uiScale) : 1
                                    border.color: Qt.colorEqual(Theme.accent, modelData.c) ? Theme.fg : Theme.line
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: Store.set("accent", modelData.c)
                                    }
                                    Accessible.role: Accessible.Button
                                    Accessible.name: modelData.name
                                }
                            }
                        }
                        Text {
                            text: (Theme.accents.find(a => Qt.colorEqual(a.c, Theme.accent)) || { name: "" }).name
                            color: Theme.dim
                            font.family: Theme.font
                            font.pixelSize: Math.round(15 * pane.uiScale)
                        }
                    }
                }
            }

            Heading { uiScale: pane.uiScale; text: "Обои" }
            SettingsCard {
                uiScale: pane.uiScale
                Item {
                    width: parent.width
                    height: wallpaperRow.height + Math.round(32 * pane.uiScale)
                    Row {
                        id: wallpaperRow
                        x: Math.round(16 * pane.uiScale)
                        y: Math.round(16 * pane.uiScale)
                        width: parent.width - Math.round(32 * pane.uiScale)
                        spacing: Math.round(10 * pane.uiScale)
                        Rectangle {
                            width: Math.round(112 * pane.uiScale)
                            height: Math.round(width * 9 / 16)
                            color: Theme.well
                            border.width: 1
                            border.color: Theme.line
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
                                font.pixelSize: Math.round(15 * pane.uiScale)
                            }
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Math.round(8 * pane.uiScale)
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
                }
            }

            Heading { uiScale: pane.uiScale; text: "Быстро" }
            SettingsCard {
                uiScale: pane.uiScale
                SettingRow {
                    uiScale: pane.uiScale
                    title: "Звуки интерфейса"
                    Toggle {
                        uiScale: pane.uiScale
                        checked: Store.settings.sounds !== false
                        onToggled: (v) => Store.set("sounds", v)
                    }
                }
                SettingRow {
                    uiScale: pane.uiScale
                    title: "Снег"
                    Toggle {
                        uiScale: pane.uiScale
                        checked: Theme.snow
                        onToggled: (v) => Store.set("snow", v ? "always" : "off")
                    }
                }
                SettingRow {
                    uiScale: pane.uiScale
                    title: "Панель задач (в сеансе Tessera)"
                    Toggle {
                        uiScale: pane.uiScale
                        checked: Theme.taskbar
                        onToggled: (v) => Store.set("taskbar", v)
                    }
                }
                SettingRow {
                    uiScale: pane.uiScale
                    title: "Экран ожидания при простое"
                    Toggle {
                        uiScale: pane.uiScale
                        checked: Theme.glanceEnabled
                        onToggled: (v) => Store.set("glanceEnabled", v)
                    }
                }
            }
        }
    }

    // Ссылка внизу правой панели
    Rectangle {
        id: quickLink
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.round(62 * pane.uiScale)
        color: ma.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised
        Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.line }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: Math.round(16 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            text: "Параметры ПК"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.DemiBold
            font.pixelSize: Math.round(18 * pane.uiScale)
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: Math.round(16 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            text: "›"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: Math.round(26 * pane.uiScale)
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
