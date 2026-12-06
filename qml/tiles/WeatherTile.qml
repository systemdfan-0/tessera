import QtQuick
import Tessera
import Tessera.Core

// Живая плитка «Погода»: температура и значок; широкая — ещё прогноз на три дня
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    readonly property bool wide: tile.size === "wide" || tile.size === "large"
    readonly property bool hasData: !isNaN(Weather.temp)
    clip: true

    Binding { target: Weather; property: "active"; value: t.live }

    function deg(v) { return (Math.round(v) > 0 ? "+" : "") + Math.round(v) + "°" }
    function dayName(iso) { return ["вс", "пн", "вт", "ср", "чт", "пт", "сб"][new Date(iso + "T12:00").getDay()] }

    // нет города или данных
    Text {
        visible: !t.hasData
        anchors.centerIn: parent
        width: parent.width - 24 * t.uiScale
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: !Weather.place ? "Укажите город в персонализации" : Weather.error ? Weather.error : "Загружаю…"
        color: Theme.dim
        font.family: Theme.font; font.pixelSize: 15 * t.uiScale
    }

    WeatherIcon {
        visible: t.hasData
        x: t.wide ? 14 * t.uiScale : t.width - width - 10 * t.uiScale
        y: t.wide ? 12 * t.uiScale : 10 * t.uiScale
        width: (t.wide ? 70 : 46) * t.uiScale; height: width
        kind: Weather.kind(Weather.code)
        day: Weather.isDay
    }
    Text {
        id: temp
        visible: t.hasData
        x: t.wide ? 96 * t.uiScale : 12 * t.uiScale
        y: t.wide ? 6 * t.uiScale : 44 * t.uiScale
        text: t.deg(Weather.temp)
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.Light; font.pixelSize: (t.wide ? 58 : 40) * t.uiScale
    }
    Text {
        visible: t.hasData
        anchors.left: temp.left; anchors.leftMargin: 2 * t.uiScale
        anchors.top: temp.bottom; anchors.topMargin: -4 * t.uiScale
        width: t.wide ? forecast.x - temp.x - 12 * t.uiScale : t.width - 24 * t.uiScale
        elide: Text.ElideRight
        text: Weather.describe(Weather.code)
        color: Theme.dim
        font.family: Theme.font; font.pixelSize: 14 * t.uiScale
    }
    // прогноз
    Row {
        id: forecast
        visible: t.wide && t.hasData && Weather.daily.length > 1
        anchors.right: parent.right; anchors.rightMargin: 12 * t.uiScale
        y: 14 * t.uiScale
        spacing: 12 * t.uiScale
        Repeater {
            model: Weather.daily.slice(1, 4)
            delegate: Column {
                required property var modelData
                spacing: 2 * t.uiScale
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: t.dayName(modelData.day); color: Theme.dim; font.family: Theme.font; font.pixelSize: 14 * t.uiScale }
                WeatherIcon { width: 30 * t.uiScale; height: width; kind: Weather.kind(modelData.code) }
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: t.deg(modelData.max); color: Theme.fg; font.family: Theme.font; font.pixelSize: 15 * t.uiScale }
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: t.deg(modelData.min); color: Theme.dim; font.family: Theme.font; font.pixelSize: 14 * t.uiScale }
            }
        }
    }
    Text {
        x: 9 * t.uiScale
        anchors.bottom: parent.bottom; anchors.bottomMargin: 7 * t.uiScale
        width: parent.width - 18 * t.uiScale
        elide: Text.ElideRight
        text: Weather.place ? Weather.place.name : "Погода"
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 14 * t.uiScale
    }
}
