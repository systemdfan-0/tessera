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
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Heading { uiScale: page.uiScale; text: "Раскладки клавиатуры" }
        SettingsCard {
            uiScale: page.uiScale
            Repeater {
                model: [
                    { id: "us", name: "EN (us)", about: "Английская" },
                    { id: "ru", name: "RU (ru)", about: "Русская" },
                    { id: "de", name: "DE (de)", about: "Немецкая" },
                    { id: "fr", name: "FR (fr)", about: "Французская" },
                    { id: "ua", name: "UK (ua)", about: "Украинская" },
                    { id: "es", name: "ES (es)", about: "Испанская" }
                ]
                delegate: SettingRow {
                    id: layoutRow
                    required property var modelData
                    readonly property bool on: InputSettings.layouts.indexOf(modelData.id) >= 0
                    uiScale: page.uiScale
                    title: modelData.name
                    description: modelData.about + (on ? " · включена" : "")
                    Toggle {
                        uiScale: page.uiScale
                        checked: layoutRow.on
                        onToggled: (v) => InputSettings.toggleLayout(modelData.id)
                    }
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Переключение раскладки"
                description: "Горячие клавиши для смены языка"
                Dropdown {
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
            }
        }

        Heading { uiScale: page.uiScale; text: "Повтор клавиш" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Задержка повтора"
                description: "Пауза перед началом автоповтора"
                Row {
                    spacing: 12 * page.uiScale
                    Slider {
                        anchors.verticalCenter: parent.verticalCenter
                        uiScale: page.uiScale
                        width: 240 * page.uiScale
                        value: Math.max(0, Math.min(1, (InputSettings.repeatDelay - 150) / 850))
                        onMoved: (v) => InputSettings.setRepeatDelay(Math.round(150 + v * 850))
                        Accessible.name: "Задержка повтора клавиш"
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 72 * page.uiScale
                        horizontalAlignment: Text.AlignRight
                        text: InputSettings.repeatDelay + " мс"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                    }
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Скорость повтора"
                description: "Символов в секунду при удержании клавиши"
                Row {
                    spacing: 12 * page.uiScale
                    Slider {
                        anchors.verticalCenter: parent.verticalCenter
                        uiScale: page.uiScale
                        width: 240 * page.uiScale
                        value: Math.max(0, Math.min(1, (InputSettings.repeatRate - 10) / 50))
                        onMoved: (v) => InputSettings.setRepeatRate(Math.round(10 + v * 50))
                        Accessible.name: "Скорость повтора клавиш"
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 72 * page.uiScale
                        horizontalAlignment: Text.AlignRight
                        text: InputSettings.repeatRate + " симв/с"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                    }
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Указатель и тачпад" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                visible: InputSettings.activeCompositor === "wayfire"
                uiScale: page.uiScale
                title: "Устройство указателя"
                description: "К чему применяются скорость и прокрутка"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [
                        { id: "touchpad", name: "Тачпад" },
                        { id: "mouse", name: "Мышь" }
                    ]
                    value: InputSettings.pointerDevice
                    onPicked: (id) => InputSettings.setPointerDevice(id)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Скорость"
                description: InputSettings.activeCompositor === "wayfire"
                    ? "Скорость " + (InputSettings.pointerDevice === "mouse" ? "мыши" : "тачпада")
                    : "Скорость мыши и тачпада"
                Row {
                    spacing: 12 * page.uiScale
                    Slider {
                        anchors.verticalCenter: parent.verticalCenter
                        uiScale: page.uiScale
                        width: 240 * page.uiScale
                        value: Math.max(0, Math.min(1, (InputSettings.pointerSpeed + 1.0) / 2.0))
                        onMoved: (v) => InputSettings.setPointerSpeed(v * 2.0 - 1.0)
                        Accessible.name: "Скорость указателя"
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 60 * page.uiScale
                        horizontalAlignment: Text.AlignRight
                        text: (InputSettings.pointerSpeed >= 0 ? "+" : "") + InputSettings.pointerSpeed.toFixed(2)
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                    }
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: InputSettings.activeCompositor === "wayfire"
                    ? "Естественная прокрутка (" + (InputSettings.pointerDevice === "mouse" ? "мышь" : "тачпад") + ")"
                    : "Естественная прокрутка"
                description: "Содержимое движется вместе с пальцами или колесом"
                Toggle {
                    uiScale: page.uiScale
                    checked: InputSettings.naturalScroll
                    onToggled: (v) => InputSettings.setNaturalScroll(v)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Касание тачпада = клик"
                description: "Лёгкое касание срабатывает как нажатие кнопки"
                Toggle {
                    uiScale: page.uiScale
                    checked: InputSettings.tapToClick
                    onToggled: (v) => InputSettings.setTapToClick(v)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Курсор" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                visible: InputSettings.availableCursorThemes.length > 0
                uiScale: page.uiScale
                title: "Тема курсора"
                description: InputSettings.cursorTheme ? "Сейчас: " + InputSettings.cursorTheme : "Используется системная тема"
                Dropdown {
                    uiScale: page.uiScale
                    options: [{ id: "__none", name: "Системная тема" }].concat(
                        InputSettings.availableCursorThemes.map(t => ({ id: t, name: t })))
                    value: InputSettings.cursorTheme || "__none"
                    onPicked: (id) => { if (id !== "__none") InputSettings.setCursorTheme(id) }
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Размер курсора"
                description: "Крупнее — заметнее на больших экранах"
                Choice {
                    compact: true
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
            }
        }

        Heading { uiScale: page.uiScale; text: "Буфер обмена" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "История буфера обмена"
                description: "Super+V открывает список скопированного"
                Toggle {
                    uiScale: page.uiScale
                    checked: Store.settings.clipboardHistory !== false
                    onToggled: (v) => Store.set("clipboardHistory", v)
                }
            }
            SettingRow {
                visible: Store.settings.clipboardHistory !== false
                uiScale: page.uiScale
                title: "Очистить историю"
                description: "Пароли не сохраняются; история живёт в памяти"
                MetroButton {
                    uiScale: page.uiScale
                    text: "Очистить"
                    onClicked: Clipboard.clearAll()
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Служебные клавиши" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Горячие клавиши оболочки"
                description: "Super+Space — раскладка, Super+V — буфер, Super+I — Параметры ПК"
            }
        }
    }
}
