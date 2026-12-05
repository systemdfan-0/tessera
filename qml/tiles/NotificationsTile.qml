import QtQuick
import Tessera
import Tessera.Core

// Живая плитка «Уведомления»: счётчик непрочитанных и последние 3 уведомления.
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    readonly property bool wide: tile.size === "wide"
    readonly property int unread: Notifications.unreadCount
    readonly property var recent: Notifications.items.slice(0, 3)
    clip: true

    readonly property string headline: unread > 0 ? String(unread) : (recent.length > 0 ? "0" : "✓")
    readonly property string subline: unread === 0
        ? (recent.length > 0 ? "все прочитаны" : "Нет уведомлений")
        : (unread % 10 === 1 && unread % 100 !== 11 ? "новое уведомление"
          : [2, 3, 4].includes(unread % 10) && ![12, 13, 14].includes(unread % 100) ? "новых уведомления"
          : "новых уведомлений")

    // Счётчик непрочитанных
    Text {
        id: big
        x: 12 * t.uiScale
        y: 4 * t.uiScale
        text: t.headline
        color: Theme.fg
        font.family: Theme.font
        font.weight: Font.Light
        font.pixelSize: (t.wide ? 54 : 42) * t.uiScale
    }

    Text {
        id: sub
        x: 14 * t.uiScale
        anchors.top: big.bottom
        width: (t.wide ? t.width * 0.36 : t.width) - 24 * t.uiScale
        text: t.subline
        wrapMode: Text.WordWrap
        maximumLineCount: 2
        elide: Text.ElideRight
        color: Theme.dim
        font.family: Theme.font
        font.pixelSize: 12 * t.uiScale
    }

    // Последние 3 уведомления (на широкой — справа, на средней — компактно под подзаголовком)
    Column {
        visible: t.recent.length > 0
        x: t.wide ? t.width * 0.38 : 14 * t.uiScale
        y: t.wide ? 12 * t.uiScale : (sub.y + sub.implicitHeight + 6 * t.uiScale)
        width: (t.wide ? t.width * 0.62 : t.width) - 24 * t.uiScale
        spacing: (t.wide ? 5 : 2) * t.uiScale

        Repeater {
            model: t.wide ? t.recent : t.recent.slice(0, 2)
            delegate: Row {
                required property var modelData
                width: parent.width
                spacing: 6 * t.uiScale

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 4 * t.uiScale
                    height: 4 * t.uiScale
                    color: modelData.read ? Qt.rgba(1, 1, 1, 0.35) : Theme.fg
                }

                Text {
                    width: Math.max(0, parent.width - 10 * t.uiScale)
                    text: {
                        const s = modelData.summary || modelData.appName || "Уведомление"
                        const b = modelData.body || ""
                        return (t.wide && b) ? (s + " — " + b) : s
                    }
                    color: modelData.read ? Theme.dim : Theme.fg
                    font.family: Theme.font
                    font.weight: modelData.read ? Font.Normal : Font.DemiBold
                    font.pixelSize: 12 * t.uiScale
                    elide: Text.ElideRight
                }
            }
        }
    }

    Text {
        x: 9 * t.uiScale
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 7 * t.uiScale
        text: "Уведомления"
        color: Theme.fg
        font.family: Theme.font
        font.pixelSize: 12 * t.uiScale
    }
}
