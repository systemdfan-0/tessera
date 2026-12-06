import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Клавиатура и мышь: раскладки, переключение, повтор клавиш, указатель, курсор и буфер обмена.
Flickable {
    id: page
    property real uiScale: 1
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Раскладки клавиатуры" }
        Text {
            width: body.width
            text: "Выбрано: " + InputSettings.layouts.join(", ").toUpperCase()
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            bottomPadding: 6 * page.uiScale
        }
        Flow {
            width: body.width
            spacing: 6 * page.uiScale
            Repeater {
                model: [
                    { id: "us", name: "EN (us)" },
                    { id: "ru", name: "RU (ru)" },
                    { id: "de", name: "DE (de)" },
                    { id: "fr", name: "FR (fr)" },
                    { id: "ua", name: "UK (ua)" },
                    { id: "es", name: "ES (es)" }
                ]
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool on: InputSettings.layouts.indexOf(modelData.id) >= 0
                    width: (body.width - 12 * page.uiScale) / 3
                    height: 36 * page.uiScale
                    color: on ? Theme.accent : "transparent"
                    border.width: on ? 0 : 1
                    border.color: Theme.faint
                    Text {
                        anchors.centerIn: parent
                        text: modelData.name
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: 15 * page.uiScale
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: InputSettings.toggleLayout(modelData.id)
                    }
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: modelData.name
                    Accessible.checked: on
                }
            }
        }
        Text {
            text: "Переключение раскладки"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            topPadding: 10 * page.uiScale
            bottomPadding: 4 * page.uiScale
        }
        Choice {
            uiScale: page.uiScale
            options: [
                { id: "alt_shift", name: "Alt+Shift" },
                { id: "win_space", name: "Super+Space" },
                { id: "alt_shift+win_space", name: "Alt+Shift + Super+Space" },
                { id: "ctrl_shift", name: "Ctrl+Shift" }
            ]
            value: InputSettings.toggleShortcut
            onPicked: (id) => InputSettings.setToggleShortcut(id)
        }

        Heading { text: "Повтор клавиш" }
        Text {
            text: "Задержка повтора · " + InputSettings.repeatDelay + " мс"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Slider {
            uiScale: page.uiScale
            value: Math.max(0, Math.min(1, (InputSettings.repeatDelay - 150) / 850))
            onMoved: (v) => InputSettings.setRepeatDelay(Math.round(150 + v * 850))
            Accessible.name: "Задержка повтора клавиш"
        }
        Text {
            text: "Скорость повтора · " + InputSettings.repeatRate + " симв/с"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            topPadding: 4 * page.uiScale
        }
        Slider {
            uiScale: page.uiScale
            value: Math.max(0, Math.min(1, (InputSettings.repeatRate - 10) / 50))
            onMoved: (v) => InputSettings.setRepeatRate(Math.round(10 + v * 50))
            Accessible.name: "Скорость повтора клавиш"
        }

        Heading { text: "Указатель и тачпад" }
        Text {
            visible: InputSettings.activeCompositor === "wayfire"
            text: "Устройство указателя"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            bottomPadding: 4 * page.uiScale
        }
        Choice {
            uiScale: page.uiScale
            visible: InputSettings.activeCompositor === "wayfire"
            options: [
                { id: "touchpad", name: "Тачпад" },
                { id: "mouse", name: "Мышь" }
            ]
            value: InputSettings.pointerDevice
            onPicked: (id) => InputSettings.setPointerDevice(id)
        }
        Text {
            text: (InputSettings.activeCompositor === "wayfire"
                   ? "Скорость " + (InputSettings.pointerDevice === "mouse" ? "мыши" : "тачпада")
                   : "Скорость мыши и тачпада")
                  + " · " + (InputSettings.pointerSpeed >= 0 ? "+" : "") + InputSettings.pointerSpeed.toFixed(2)
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            topPadding: 6 * page.uiScale
        }
        Slider {
            uiScale: page.uiScale
            value: Math.max(0, Math.min(1, (InputSettings.pointerSpeed + 1.0) / 2.0))
            onMoved: (v) => InputSettings.setPointerSpeed(v * 2.0 - 1.0)
            Accessible.name: "Скорость указателя"
        }
        Toggle {
            text: InputSettings.activeCompositor === "wayfire"
                  ? "Естественная прокрутка (" + (InputSettings.pointerDevice === "mouse" ? "мышь" : "тачпад") + ")"
                  : "Естественная прокрутка"
            checked: InputSettings.naturalScroll
            onToggled: (v) => InputSettings.setNaturalScroll(v)
        }
        Toggle {
            text: "Касание тачпада = клик"
            checked: InputSettings.tapToClick
            onToggled: (v) => InputSettings.setTapToClick(v)
        }

        Heading { text: "Курсор" }
        Text {
            visible: InputSettings.availableCursorThemes.length > 0
            text: "Тема курсора" + (InputSettings.cursorTheme ? " · " + InputSettings.cursorTheme : "")
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            bottomPadding: 6 * page.uiScale
        }
        Flow {
            visible: InputSettings.availableCursorThemes.length > 0
            width: body.width
            spacing: 6 * page.uiScale
            Repeater {
                model: InputSettings.availableCursorThemes
                delegate: Rectangle {
                    required property string modelData
                    readonly property bool on: InputSettings.cursorTheme === modelData
                    width: (body.width - 6 * page.uiScale) / 2
                    height: 34 * page.uiScale
                    color: on ? Theme.accent : "transparent"
                    border.width: on ? 0 : 1
                    border.color: Theme.faint
                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 12 * page.uiScale
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                        elide: Text.ElideRight
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: InputSettings.setCursorTheme(modelData)
                    }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData
                    Accessible.checked: on
                }
            }
        }
        Text {
            text: "Размер курсора"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            topPadding: 10 * page.uiScale
            bottomPadding: 4 * page.uiScale
        }
        Choice {
            uiScale: page.uiScale
            options: [
                { id: "16", name: "16 px" },
                { id: "24", name: "24 px" },
                { id: "32", name: "32 px" },
                { id: "48", name: "48 px" }
            ]
            value: String(InputSettings.cursorSize)
            onPicked: (id) => InputSettings.setCursorSize(Number(id))
        }

        Heading { text: "Буфер обмена" }
        Toggle {
            text: "История буфера обмена (Super+V)"
            checked: Store.settings.clipboardHistory !== false
            onToggled: (v) => Store.set("clipboardHistory", v)
        }
        MetroButton {
            uiScale: page.uiScale
            visible: Store.settings.clipboardHistory !== false
            text: "Очистить историю"
            onClicked: Clipboard.clearAll()
        }
        Text {
            width: body.width
            wrapMode: Text.WordWrap
            topPadding: 6 * page.uiScale
            text: "Пароли и секретные буферы не сохраняются. История живёт в памяти; на диск попадают только закреплённые записи."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }

        Heading { text: "Служебные клавиши" }
        Text {
            width: body.width
            wrapMode: Text.WordWrap
            text: "Super+Space переключает раскладку (если выбрано), Super+V открывает историю буфера обмена, Super+I — «Параметры ПК»."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
            lineHeight: 1.15
        }
    }
}
