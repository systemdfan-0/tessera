pragma Singleton
import QtQuick
import Tessera.Core

// Погода с Open-Meteo (без ключа). Город хранится в настройках: { name, lat, lon }.
QtObject {
    id: w
    readonly property var place: Store.settings.weatherCity ? Store.settings.weatherCity : null
    property bool active: false
    property bool loading: false
    property string error: ""
    property real temp: NaN
    property int code: -1
    property bool isDay: true
    property var daily: []          // [{ day, max, min, code }]
    property real updatedAt: 0     // мс, 0 — ещё не загружали

    function kind(c) {
        if (c === 0 || c === 1) return "clear"
        if (c === 2) return "partly"
        if (c === 3) return "cloud"
        if (c === 45 || c === 48) return "fog"
        if ((c >= 71 && c <= 77) || c === 85 || c === 86) return "snow"
        if (c >= 95) return "storm"
        if (c >= 51) return "rain"
        return "cloud"
    }
    function describe(c) {
        const t = { 0: "Ясно", 1: "Почти ясно", 2: "Переменная облачность", 3: "Пасмурно", 45: "Туман", 48: "Изморозь",
                    51: "Морось", 53: "Морось", 55: "Сильная морось", 56: "Ледяная морось", 57: "Ледяная морось",
                    61: "Небольшой дождь", 63: "Дождь", 65: "Ливень", 66: "Ледяной дождь", 67: "Ледяной дождь",
                    71: "Небольшой снег", 73: "Снег", 75: "Сильный снег", 77: "Снежная крупа",
                    80: "Ливень", 81: "Ливень", 82: "Сильный ливень", 85: "Снегопад", 86: "Сильный снегопад",
                    95: "Гроза", 96: "Гроза с градом", 99: "Гроза с градом" }
        return t[c] !== undefined ? t[c] : ""
    }

    function get(url, done) {
        const x = new XMLHttpRequest()
        x.onreadystatechange = function () {
            if (x.readyState !== XMLHttpRequest.DONE) return
            if (x.status !== 200) { done(null); return }
            try { done(JSON.parse(x.responseText)) } catch (e) { done(null) }
        }
        x.open("GET", url)
        x.send()
    }

    function refresh() {
        if (!place || loading) return
        loading = true
        get("https://api.open-meteo.com/v1/forecast?latitude=" + place.lat + "&longitude=" + place.lon
            + "&current=temperature_2m,weather_code,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=4",
            function (d) {
                w.loading = false
                if (!d || !d.current) { w.error = "Нет связи с сервисом погоды"; return }
                w.error = ""
                w.temp = d.current.temperature_2m
                w.code = d.current.weather_code
                w.isDay = d.current.is_day === 1
                const out = []
                for (let i = 0; i < d.daily.time.length; i++)
                    out.push({ day: d.daily.time[i], max: d.daily.temperature_2m_max[i], min: d.daily.temperature_2m_min[i], code: d.daily.weather_code[i] })
                w.daily = out
                w.updatedAt = Date.now()
            })
    }

    // Найти город и запомнить; done(ok, текст)
    function setCity(name, done) {
        name = String(name).trim()
        if (!name) { Store.set("weatherCity", null); temp = NaN; code = -1; daily = []; if (done) done(true, ""); return }
        get("https://geocoding-api.open-meteo.com/v1/search?count=1&language=ru&name=" + encodeURIComponent(name), function (d) {
            const r = d && d.results && d.results[0]
            if (!r) { if (done) done(false, d ? "Город не найден" : "Нет связи"); return }
            Store.set("weatherCity", { name: r.name, lat: r.latitude, lon: r.longitude, country: r.country || "" })
            w.refresh()
            if (done) done(true, r.name + (r.country ? ", " + r.country : ""))
        })
    }

    onPlaceChanged: { temp = NaN; code = -1; daily = []; updatedAt = 0; if (active) refresh() }
    onActiveChanged: if (active && Date.now() - updatedAt > 20 * 60000) refresh()
    property Timer timer: Timer { interval: 30 * 60000; repeat: true; running: w.active && w.place !== null; onTriggered: w.refresh() }
}
