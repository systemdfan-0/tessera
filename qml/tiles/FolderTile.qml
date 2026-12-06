import QtQuick
import Tessera
import Tessera.Core

// Плитка папки: Загрузки, Документы, Изображения…
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    readonly property bool small: tile.size === "small"
    readonly property var info: ({
        downloads: { name: "Загрузки", icon: "folder-download" },
        documents: { name: "Документы", icon: "folder-documents" },
        pictures: { name: "Изображения", icon: "folder-pictures" },
        music: { name: "Музыка", icon: "folder-music" },
        videos: { name: "Видео", icon: "folder-videos" },
        home: { name: "Домашняя папка", icon: "user-home" }
    })[tile.folder || "home"] || { name: "Папка", icon: "folder" }

    Image {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: t.small ? 0 : -t.height * 0.06
        readonly property real s: t.small ? t.height * 0.6 : Math.min(t.height * 0.44, 72 * t.uiScale)
        width: s; height: s
        sourceSize: Qt.size(Math.ceil(s * 1.5), Math.ceil(s * 1.5))
        source: Theme.iconUrl(t.info.icon)
        mipmap: true
    }
    Text {
        visible: !t.small
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        text: t.info.name
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 15 * t.uiScale
    }
}
