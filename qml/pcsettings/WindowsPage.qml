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
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Оформление окон" }
        Toggle {
            text: "Заголовки окон"
            checked: InputSettings.windowDecorations
            onToggled: (v) => InputSettings.setWindowDecorations(v)
        }
        Text {
            visible: !InputSettings.windowDecorations
            width: body.width
            wrapMode: Text.WordWrap
            text: "Окна без серверных заголовков (Metro) · Super+↑ развернуть, Alt+F4 закрыть"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 12 * page.uiScale
        }

        Heading { text: "Анимации окон" }
        Item {
            width: body.width
            height: animChoice.implicitHeight
            enabled: InputSettings.activeCompositor === "wayfire"
            opacity: enabled ? 1.0 : 0.45
            Choice {
                id: animChoice
                uiScale: page.uiScale
                options: [
                    { id: "normal", name: "Обычные" },
                    { id: "simple", name: "Упрощённые" },
                    { id: "off", name: "Выкл." }
                ]
                value: InputSettings.windowAnimations
                onPicked: (id) => InputSettings.setWindowAnimations(id)
            }
        }
        Text {
            visible: InputSettings.activeCompositor !== "wayfire" || InputSettings.windowAnimations === "simple"
            width: body.width
            wrapMode: Text.WordWrap
            text: InputSettings.activeCompositor !== "wayfire"
                ? "В сеансе labwc анимации окон не поддерживаются — переключите композитор на Wayfire"
                : "Только плавное проявление и затухание (fade, 120 мс)"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 12 * page.uiScale
            topPadding: 4 * page.uiScale
        }

        Heading { text: "Композитор сеанса" }
        Choice {
            uiScale: page.uiScale
            options: [
                { id: "wayfire", name: "Wayfire" },
                { id: "labwc", name: "labwc (слабые ПК)" }
            ]
            value: InputSettings.preferredCompositor
            onPicked: (id) => InputSettings.setPreferredCompositor(id)
        }
        Text {
            width: body.width
            wrapMode: Text.WordWrap
            text: "Применится после повторного входа в сеанс (сейчас: " + InputSettings.activeCompositor + ")"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 12 * page.uiScale
            topPadding: 4 * page.uiScale
        }

        Heading { text: "Цвета приложений" }
        Toggle {
            text: "Применять цвета к приложениям"
            checked: Theme.appThemeSync
            onToggled: (v) => Store.set("appThemeSync", v)
        }
        Text {
            width: body.width
            wrapMode: Text.WordWrap
            text: "Тёмная тема, акцент и плоские углы для GTK-приложений. Внимание: эти настройки общие с GNOME — после возвращения в GNOME тема и шрифт останутся изменёнными"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 12 * page.uiScale
        }
    }
}
