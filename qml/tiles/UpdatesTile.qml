import QtQuick
import Tessera
import Tessera.Core

// Живая плитка «Обновления»: сколько пакетов ждёт обновления; широкая — ещё и список
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    readonly property bool wide: tile.size === "wide"
    clip: true

    Binding { target: Updates; property: "active"; value: t.live }

    readonly property string headline: Updates.count > 0 ? String(Updates.count) : Updates.count === 0 ? "✓" : "…"
    readonly property string subline: !Updates.available && Updates.error ? Updates.error
                                     : Updates.checking && Updates.count < 0 ? "Проверяю…"
                                     : Updates.error ? Updates.error
                                     : Updates.count === 0 ? "Всё обновлено"
                                     : Updates.count > 0 ? (Updates.count % 10 === 1 && Updates.count % 100 !== 11 ? "пакет ждёт обновления"
                                                            : [2, 3, 4].includes(Updates.count % 10) && ![12, 13, 14].includes(Updates.count % 100) ? "пакета ждут обновления"
                                                            : "пакетов ждут обновления")
                                     : ""

    Text {
        id: big
        x: 12 * t.uiScale; y: 4 * t.uiScale
        text: t.headline
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.Light; font.pixelSize: (t.wide ? 54 : 46) * t.uiScale
    }
    Text {
        x: 14 * t.uiScale
        anchors.top: big.bottom
        width: (t.wide ? t.width * 0.45 : t.width) - 24 * t.uiScale
        text: t.subline
        wrapMode: Text.WordWrap
        maximumLineCount: 3
        elide: Text.ElideRight
        color: Theme.dim
        font.family: Theme.font; font.pixelSize: 12 * t.uiScale
    }
    // список пакетов на широкой плитке
    Column {
        visible: t.wide && Updates.count > 0
        x: t.width * 0.48
        y: 12 * t.uiScale
        width: t.width * 0.5 - 12 * t.uiScale
        spacing: 1 * t.uiScale
        Repeater {
            model: Updates.packages.slice(0, Math.max(1, Math.floor((t.height - 44 * t.uiScale) / (17 * t.uiScale))))
            delegate: Text {
                required property string modelData
                width: parent.width
                elide: Text.ElideRight
                text: modelData
                color: Theme.fg
                font.family: Theme.font; font.pixelSize: 12 * t.uiScale
            }
        }
    }
    // крутилка во время проверки
    Rectangle {
        visible: Updates.checking
        anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.margins: 12 * t.uiScale
        width: 6 * t.uiScale; height: width; radius: width / 2
        color: Theme.fg
        SequentialAnimation on opacity { running: Updates.checking; loops: Animation.Infinite; NumberAnimation { to: 0.2; duration: 500 } NumberAnimation { to: 1; duration: 500 } }
    }
    Text {
        x: 9 * t.uiScale
        anchors.bottom: parent.bottom; anchors.bottomMargin: 7 * t.uiScale
        text: "Обновления"
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 12 * t.uiScale
    }
}
