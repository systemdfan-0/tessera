import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Окна и анимации: заголовки, эффекты Wayfire, выбор композитора и цвета приложений.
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

        Heading { uiScale: page.uiScale; text: "Окна" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Заголовки окон"
                description: InputSettings.windowDecorations
                    ? "Полоса с названием и кнопками сверху окна"
                    : "Окна без заголовков (Metro) · Super+↑ развернуть, Alt+F4 закрыть"
                Toggle {
                    uiScale: page.uiScale
                    checked: InputSettings.windowDecorations
                    onToggled: (v) => InputSettings.setWindowDecorations(v)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Анимации" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Движение окон"
                description: InputSettings.activeCompositor !== "wayfire"
                    ? "В сеансе labwc анимации окон не поддерживаются — переключите композитор на Wayfire"
                    : InputSettings.windowAnimations === "simple"
                      ? "Только плавное проявление и затухание (fade, 120 мс)"
                      : "Открытие, закрытие и переключение окон"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    enabled: InputSettings.activeCompositor === "wayfire"
                    options: [
                        { id: "normal", name: "Обычные" },
                        { id: "simple", name: "Упрощённые" },
                        { id: "off", name: "Выкл." }
                    ]
                    value: InputSettings.windowAnimations
                    onPicked: (id) => InputSettings.setWindowAnimations(id)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Композитор сеанса" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Композитор"
                description: "Применится после повторного входа в сеанс (сейчас: " + InputSettings.activeCompositor + ")"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [
                        { id: "wayfire", name: "Wayfire" },
                        { id: "labwc", name: "labwc (слабые ПК)" }
                    ]
                    value: InputSettings.preferredCompositor
                    onPicked: (id) => InputSettings.setPreferredCompositor(id)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Цвета приложений" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Применять цвета к приложениям"
                description: "Тёмная тема и акцент для GTK; общие с GNOME"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.appThemeSync
                    onToggled: (v) => Store.set("appThemeSync", v)
                }
            }
        }
    }
}
