import QtQuick
import Tessera
import Tessera.Core

// Подпись группы настроек над карточкой: мелко, полужирно, приглушённо.
Text {
    id: hd
    property real uiScale: 1
    width: parent ? parent.width : 300
    topPadding: 22 * hd.uiScale
    bottomPadding: 8 * hd.uiScale
    color: Theme.muted
    font.family: Theme.font; font.weight: Font.DemiBold; font.pixelSize: 13 * hd.uiScale
}
