import QtQuick
import Tessera
import Tessera.Core

// Плитка приложения. Живая: игра Steam показывает обложку, Steam — последнюю игру,
// остальные программы иногда «подглядывают» на последний открытый файл
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: false
    readonly property var app: Apps.get(tile.appId)
    readonly property bool small: tile.size === "small"
    readonly property bool wide: tile.size === "wide"
    readonly property var game: Live.steamGame(tile.appId)
    readonly property bool isGame: !!game.gameId
    readonly property bool isSteamClient: !isGame && /(^|\.)steam$/i.test(tile.appId)
    property var last: ({})
    property var recent: ({})
    readonly property bool hasPeek: live && !small && (isSteamClient ? !!last.gameId : !!recent.name)
    readonly property int badgeCount: Notifications.unreadCount > 0 ? Notifications.unreadForApp(t.tile.appId, t.app.name || "") : 0
    property bool peek: false
    clip: true

    function refresh() {
        if (!live || small) return
        if (isSteamClient) last = Live.steamLast()
        else if (!isGame) recent = Live.recentFor(tile.appId)
    }
    Component.onCompleted: refresh()
    onLiveChanged: { refresh(); if (!live) peek = false }
    Timer { interval: 30000; running: t.live && !t.isGame; repeat: true; onTriggered: t.refresh() }
    // у каждой плитки свой ритм, чтобы не переворачивались хором
    Timer {
        interval: 6000 + ((t.tile.key || "").charCodeAt(0) % 7) * 900
        running: t.hasPeek
        repeat: true
        onTriggered: t.peek = !t.peek
    }

    // ----- лицо 1: иконка или обложка игры -----
    Item {
        id: strip
        width: t.width
        height: t.height * 2
        y: t.peek && t.hasPeek ? -t.height : 0
        Behavior on y { NumberAnimation { duration: 750; easing.type: Easing.OutQuint } }

        Item {
            width: t.width; height: t.height
            Image {
                anchors.fill: parent
                visible: t.isGame && !t.tile.icon && status === Image.Ready
                fillMode: Image.PreserveAspectCrop
                source: t.isGame ? (t.wide ? (t.game.header || t.game.hero || t.game.cover) : (t.game.cover || t.game.header)) : ""
                sourceSize: Qt.size(Math.ceil(t.width * 1.5), Math.ceil(t.height * 1.5))
                asynchronous: true
            }
            Image {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: t.small ? 0 : -t.height * 0.06
                visible: !t.isGame || !t.game.cover && !t.game.header || !!t.tile.icon
                readonly property real s: t.small ? t.height * 0.62 : Math.min(t.height * 0.46, 76 * t.uiScale)
                width: s; height: s
                sourceSize: Qt.size(Math.ceil(s * 1.5), Math.ceil(s * 1.5))
                source: Theme.iconSource(t.tile.icon || t.app.iconName)
                smooth: true
                mipmap: true
            }
        }

        // ----- лицо 2: последняя игра Steam или последний файл -----
        Item {
            y: t.height
            width: t.width; height: t.height
            Image {
                id: peekImg
                anchors.fill: parent
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                sourceSize: Qt.size(Math.ceil(t.width * 1.5), Math.ceil(t.height * 1.5))
                source: t.isSteamClient ? (t.wide ? (t.last.header || t.last.cover || "") : (t.last.cover || t.last.header || ""))
                      : (t.recent.image ? t.recent.url : "")
                visible: status === Image.Ready
            }
            Column {
                visible: !peekImg.visible
                x: 12 * t.uiScale; y: 12 * t.uiScale
                width: t.width - 24 * t.uiScale
                spacing: 2 * t.uiScale
                Text {
                    text: "Недавнее"
                    color: Theme.dim
                    font.family: Theme.font; font.pixelSize: 14 * t.uiScale
                }
                Text {
                    width: parent.width
                    text: t.isSteamClient ? (t.last.name || "") : (t.recent.name || "")
                    color: Theme.fg
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: t.wide ? 2 : 3
                    elide: Text.ElideRight
                    font.family: Theme.font; font.weight: Font.DemiBold; font.pixelSize: 18 * t.uiScale
                }
                Text {
                    visible: !t.isSteamClient && !!t.recent.folder
                    width: parent.width
                    text: "в папке «" + (t.recent.folder || "") + "»"
                    color: Theme.dim
                    elide: Text.ElideRight
                    font.family: Theme.font; font.pixelSize: 14 * t.uiScale
                }
            }
        }
    }

    Rectangle {
        visible: !t.small && (t.isGame || (t.peek && peekImg.visible))
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 40 * t.uiScale
        gradient: Gradient { GradientStop { position: 0; color: "transparent" } GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.6) } }
    }
    Text {
        visible: !t.small
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.rightMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        text: t.tile.title || (t.peek && t.hasPeek && t.isSteamClient ? "Продолжить: " + (t.last.name || "")
            : t.isGame ? (t.game.name || t.app.name) : (t.app.name || t.tile.appId))
        color: Theme.fg
        font.family: Theme.font
        font.pixelSize: 15 * t.uiScale
        elide: Text.ElideRight
    }

    // Бейдж-счётчик непрочитанных уведомлений для этого приложения
    Rectangle {
        visible: t.badgeCount > 0
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: (t.small ? 4 : 7) * t.uiScale
        height: (t.small ? 18 : 22) * t.uiScale
        width: Math.max(height, badgeText.implicitWidth + 10 * t.uiScale)
        color: Qt.rgba(0.10, 0.10, 0.12, 0.92)
        border.width: Math.max(1, 1.5 * t.uiScale)
        border.color: Theme.fg

        Text {
            id: badgeText
            anchors.centerIn: parent
            text: t.badgeCount > 99 ? "99+" : String(t.badgeCount)
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.DemiBold
            font.pixelSize: (t.small ? 13 : 14) * t.uiScale
        }
    }
}
