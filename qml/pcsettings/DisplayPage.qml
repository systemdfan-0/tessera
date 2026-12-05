import QtQuick
import Tessera
import "../controls"

// Экран: раздел появится позже (#later).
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
        spacing: 10 * page.uiScale

        Text {
            text: "Скоро"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Light
            font.pixelSize: 34 * page.uiScale
        }
        Text {
            width: body.width
            wrapMode: Text.WordWrap
            text: "Настройки экрана: разрешение, частота обновления, масштаб и расположение мониторов — появятся в одном из следующих обновлений (#later)."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
            lineHeight: 1.2
        }
    }
}
