import QtQuick
import Tessera
import Tessera.Core

// Заголовок раздела в панели настроек
Text {
    id: hd
    property real uiScale: 1
    width: parent ? parent.width : 300
    topPadding: 18 * hd.uiScale
    bottomPadding: 6 * hd.uiScale
    color: Theme.fg
    font.family: Theme.font; font.weight: Font.DemiBold; font.pixelSize: 16 * hd.uiScale
}
