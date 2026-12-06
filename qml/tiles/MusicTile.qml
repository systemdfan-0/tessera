import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Живая плитка «Музыка»: что играет в любом плеере с MPRIS. Нажатие — пауза/продолжить
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    readonly property bool wide: tile.size === "wide"
    clip: true

    Image {
        id: art
        visible: Media.hasPlayer && status === Image.Ready
        width: t.wide ? t.height : t.width
        height: t.height
        fillMode: Image.PreserveAspectCrop
        source: Media.artUrl
        sourceSize: Qt.size(Math.ceil(width * 1.5), Math.ceil(height * 1.5))
        asynchronous: true
        opacity: t.wide ? 1 : 0.55
    }
    // нота, если обложки нет
    Shape {
        visible: !art.visible
        x: t.wide ? (t.height - width) / 2 : (t.width - width) / 2
        y: (t.height - height) / 2 - 8 * t.uiScale
        width: 46 * t.uiScale; height: width
        ShapePath {
            strokeColor: "transparent"; fillColor: Theme.fg
            scale: Qt.size(t.uiScale * 46 / 24, t.uiScale * 46 / 24)
            PathSvg { path: "M9 18.5a3 3 0 1 1-2-2.83V4l12-2v13.5a3 3 0 1 1-2-2.83V6.3L9 7.6z" }
        }
    }
    Column {
        x: t.wide ? t.height + 12 * t.uiScale : 10 * t.uiScale
        y: 12 * t.uiScale
        width: (t.wide ? t.width - t.height : t.width) - 22 * t.uiScale
        spacing: 2 * t.uiScale
        visible: Media.hasPlayer
        Text {
            width: parent.width
            text: Media.title || "Без названия"
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.DemiBold; font.pixelSize: (t.wide ? 18 : 17) * t.uiScale
            elide: Text.ElideRight
            maximumLineCount: t.wide ? 2 : 1
            wrapMode: Text.WordWrap
        }
        Text {
            width: parent.width
            text: Media.artist
            color: Theme.dim
            font.family: Theme.font; font.pixelSize: 16 * t.uiScale
            elide: Text.ElideRight
        }
    }
    Text {
        visible: !Media.hasPlayer && t.wide
        x: t.height + 6 * t.uiScale
        y: 14 * t.uiScale
        width: t.width - t.height - 16 * t.uiScale
        text: "Сейчас ничего не играет"
        wrapMode: Text.WordWrap
        color: Theme.dim
        font.family: Theme.font; font.pixelSize: 17 * t.uiScale
    }
    Text {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: (t.wide && art.visible ? t.height : 0) + 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        text: Media.hasPlayer ? (Media.playing ? "Играет" : "Пауза") + (Media.player ? " · " + Media.player : "") : "Музыка"
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 15 * t.uiScale
    }
}
