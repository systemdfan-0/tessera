import QtQuick
import Tessera
import Tessera.Core

// Карточка группы настроек: общая подложка, строки внутри разделены тонкой линией
// (линию рисует сама SettingRow, если она не первая).
Rectangle {
    id: card
    property real uiScale: 1
    default property alias rows: col.data
    width: parent ? parent.width : 300
    height: col.height
    color: Theme.surface
    border.width: 1
    border.color: Theme.line
    Column { id: col; width: parent.width }
}
