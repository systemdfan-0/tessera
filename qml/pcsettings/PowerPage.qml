import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Питание: уровень батареи; режимы сна появятся позже (#later).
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

        Heading { uiScale: page.uiScale; text: "Состояние" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Батарея"
                description: Sys.battery >= 0
                    ? (Sys.charging ? "Идёт зарядка" : "Работает от батареи")
                    : "Батарея не найдена"
                Text {
                    visible: Sys.battery >= 0
                    text: Sys.battery + "%"
                    color: Sys.charging ? Theme.accent : Theme.fg
                    font.family: Theme.font
                    font.weight: Font.Medium
                    font.pixelSize: 16 * page.uiScale
                }
            }
        }
        Text {
            topPadding: 14 * page.uiScale
            width: body.width
            wrapMode: Text.WordWrap
            text: "Режимы сна, действия при закрытии крышки и разрядке батареи появятся в одном из следующих обновлений."
            color: Theme.muted
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
    }
}
