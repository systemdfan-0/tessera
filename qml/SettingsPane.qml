import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Персонализация: выезжает справа, как панель «Параметры» в Windows 8
Rectangle {
    id: pane
    property real uiScale: 1
    property bool confirmReset: false
    signal close()
    signal reset()
    color: "#1D1D1D"

    MouseArea { anchors.fill: parent }

    component Toggle: Item {
        id: tg
        property string text
        property bool checked
        signal toggled(bool v)
        width: parent ? parent.width : 300
        height: 56 * pane.uiScale
        Text {
            anchors.left: parent.left
            anchors.right: sw.left
            anchors.rightMargin: 12 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            text: tg.text
            wrapMode: Text.WordWrap
            color: Theme.fg
            font.family: Theme.font; font.pixelSize: 15 * pane.uiScale
        }
        // переключатель Metro: прямоугольник с бегунком
        Rectangle {
            id: sw
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 50 * pane.uiScale; height: 20 * pane.uiScale
            color: "transparent"
            border.width: 2 * pane.uiScale
            border.color: Theme.fg
            Rectangle {
                x: 4 * pane.uiScale; y: 4 * pane.uiScale
                height: parent.height - 8 * pane.uiScale
                width: tg.checked ? parent.width - 8 * pane.uiScale - 12 * pane.uiScale : 0
                color: Theme.accent
                Behavior on width { NumberAnimation { duration: 160 } }
            }
            Rectangle {
                width: 12 * pane.uiScale; height: 26 * pane.uiScale
                anchors.verticalCenter: parent.verticalCenter
                x: tg.checked ? parent.width - width : 0
                color: Theme.fg
                Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            }
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tg.toggled(!tg.checked) }
    }

    component Heading: Text {
        width: parent ? parent.width : 300
        topPadding: 18 * pane.uiScale
        bottomPadding: 6 * pane.uiScale
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.DemiBold; font.pixelSize: 16 * pane.uiScale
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
            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 28 * pane.uiScale
        }
    }

    Flickable {
        anchors.top: head.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        contentHeight: body.height + 40 * pane.uiScale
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
                font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
            }

            Heading { text: "Фон начального экрана" }
            Row {
                spacing: 8 * pane.uiScale
                Repeater {
                    model: [{ id: "tint", name: "Из акцента" }, { id: "graphite", name: "Графит" }, { id: "black", name: "Чёрный" }]
                    delegate: Rectangle {
                        required property var modelData
                        width: (body.width - 16 * pane.uiScale) / 3
                        height: 64 * pane.uiScale
                        color: modelData.id === "black" ? "#000000" : modelData.id === "graphite" ? "#1E1E1E" : Qt.hsla(Theme.accent.hslHue, Math.min(0.62, Theme.accent.hslSaturation * 0.8), 0.12, 1)
                        border.width: Theme.backgroundStyle === modelData.id ? 3 * pane.uiScale : 1
                        border.color: Theme.backgroundStyle === modelData.id ? Theme.fg : Theme.faint
                        Text {
                            anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 8 * pane.uiScale
                            text: modelData.name; color: Theme.fg
                            font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("background", modelData.id) }
                    }
                }
            }
            Toggle { text: "Узор с параллаксом"; checked: Theme.pattern; onToggled: (v) => Store.set("pattern", v) }

            Heading { text: "Снег" }
            Row {
                spacing: 8 * pane.uiScale
                Repeater {
                    model: [{ id: "auto", name: "20 дек — 10 янв" }, { id: "always", name: "Всегда" }, { id: "off", name: "Выключен" }]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool on: Theme.snowMode === modelData.id
                        width: (body.width - 16 * pane.uiScale) / 3
                        height: 40 * pane.uiScale
                        color: on ? Theme.accent : "transparent"
                        border.width: on ? 0 : 1
                        border.color: Theme.faint
                        Text {
                            anchors.centerIn: parent
                            text: modelData.name; color: Theme.fg
                            font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("snow", modelData.id) }
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: "Снег: " + modelData.name
                    }
                }
            }

            Heading { text: "Плитки" }
            Toggle { text: "Цвет плитки по иконке приложения"; checked: Theme.iconColors; onToggled: (v) => Store.set("iconColors", v) }
            Toggle { text: "Больше плиток на экране"; checked: Theme.moreTiles; onToggled: (v) => Store.set("moreTiles", v) }

            Heading { text: "Поведение" }
            Toggle { text: "Прятать Пуск после запуска приложения"; checked: Store.settings.hideAfterLaunch !== false; onToggled: (v) => Store.set("hideAfterLaunch", v) }

            Heading { text: "Клавиша Super" }
            Text {
                width: body.width
                wrapMode: Text.WordWrap
                text: "Назначьте команду «tessera-shell» на клавишу Super или Super+S в настройках клавиатуры вашего окружения. Повторное нажатие прячет Пуск."
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                lineHeight: 1.15
            }

            Heading { text: "Начальный экран" }
            Rectangle {
                width: resetText.implicitWidth + 32 * pane.uiScale
                height: 38 * pane.uiScale
                color: rm.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                border.width: 2 * pane.uiScale
                border.color: pane.confirmReset ? "#FF6B6B" : Theme.fg
                Text {
                    id: resetText
                    anchors.centerIn: parent
                    text: pane.confirmReset ? "Точно сбросить раскладку?" : "Вернуть плитки по умолчанию"
                    color: Theme.fg
                    font.family: Theme.font; font.pixelSize: 14 * pane.uiScale
                }
                MouseArea {
                    id: rm
                    anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: { if (pane.confirmReset) { pane.confirmReset = false; pane.reset() } else pane.confirmReset = true }
                }
            }

            Text {
                topPadding: 30 * pane.uiScale
                width: body.width
                wrapMode: Text.WordWrap
                text: "Tessera " + Shell.version + "\nРаскладка: " + Store.path
                color: Qt.rgba(1, 1, 1, 0.4)
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }
        }
    }
    onVisibleChanged: if (!visible) confirmReset = false
}
