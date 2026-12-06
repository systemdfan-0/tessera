pragma Singleton
import QtQuick
import Tessera
import Tessera.Core

QtObject {
    id: theme
    // Двадцать цветов акцента в духе Metro
    readonly property var accents: [
        { name: "Лайм", c: "#A4C400" }, { name: "Зелёный", c: "#60A917" }, { name: "Изумруд", c: "#008A00" }, { name: "Бирюза", c: "#00ABA9" },
        { name: "Голубой", c: "#1BA1E2" }, { name: "Кобальт", c: "#0050EF" }, { name: "Индиго", c: "#6A00FF" }, { name: "Фиалка", c: "#AA00FF" },
        { name: "Розовый", c: "#F472D0" }, { name: "Маджента", c: "#D80073" }, { name: "Кармин", c: "#A20025" }, { name: "Красный", c: "#E51400" },
        { name: "Оранжевый", c: "#FA6800" }, { name: "Янтарь", c: "#F0A30A" }, { name: "Жёлтый", c: "#E3C800" }, { name: "Коричневый", c: "#825A2C" },
        { name: "Олива", c: "#6D8764" }, { name: "Сталь", c: "#647687" }, { name: "Лиловый", c: "#76608A" }, { name: "Сиена", c: "#A0522D" }
    ]
    readonly property color accent: Store.settings.accent ? Store.settings.accent : "#1BA1E2"
    readonly property string backgroundStyle: Store.settings.background ? Store.settings.background : "tint"
    readonly property color bg: backgroundStyle === "black" ? "#000000"
                              : backgroundStyle === "graphite" ? "#1E1E1E"
                              : Qt.hsla(accent.hslHue, Math.min(0.62, accent.hslSaturation * 0.8), 0.12, 1)
    readonly property bool pattern: Store.settings.pattern !== false
    readonly property bool iconColors: Store.settings.iconColors !== false
    readonly property bool moreTiles: Store.settings.moreTiles === true
    readonly property bool musicPulse: Store.settings.musicPulse === true
    // Экран ожидания (не блокировка — без пароля)
    readonly property bool glanceEnabled: Store.settings.glanceEnabled === true
    readonly property int glanceMinutes: Store.settings.glanceMinutes !== undefined ? Store.settings.glanceMinutes : 5
    readonly property bool taskbar: Store.settings.taskbar !== false
    // Базовая высота панели задач (до масштабирования по uiScale)
    readonly property int taskbarBaseHeight: 44
    readonly property int taskbarGap: 8
    // По умолчанию выключено: gsettings и ~/.config/gtk-3.0/gtk.css общие с GNOME
    readonly property bool appThemeSync: Store.settings.appThemeSync === true
    readonly property string tileStyle: Store.settings.tileStyle === "glass" ? "glass" : "flat"

    // Обои: none | image | pixel | ascii
    readonly property string wallpaper: Store.settings.wallpaper ? Store.settings.wallpaper : "none"
    readonly property string wallpaperImage: Store.settings.wallpaperImage ? Store.settings.wallpaperImage : ""
    readonly property string pixelScene: Store.settings.pixelScene ? Store.settings.pixelScene : "mountains"
    readonly property int pixelSeed: Store.settings.pixelSeed !== undefined ? Store.settings.pixelSeed : 7
    readonly property string asciiSource: Store.settings.asciiSource ? Store.settings.asciiSource : "pixel"
    readonly property string asciiStyle: Store.settings.asciiStyle ? Store.settings.asciiStyle : "dots"

    readonly property var recentWallpapers: Store.settings.recentWallpapers ? Store.settings.recentWallpapers : []
    // Поставить картинку обоями и запомнить её среди последних шести
    function useImage(path) {
        if (!path) return
        path = String(path)
        if (path.startsWith("file://")) path = decodeURIComponent(path.slice(7))
        Store.set("recentWallpapers", [path].concat(recentWallpapers.filter(p => p !== path)).slice(0, 6))
        Store.set("wallpaperImage", path)
        if (wallpaper !== "ascii" || asciiSource !== "image") Store.set("wallpaper", "image")
    }
    function isImageUrl(u) { return /\.(png|jpe?g|webp|bmp)$/i.test(String(u)) }

    // Новогодний снег: auto — с 20 декабря по 10 января
    readonly property string snowMode: Store.settings.snow ? Store.settings.snow : "auto"
    property date today: new Date()
    property Timer dayTimer: Timer { interval: 3600000; running: true; repeat: true; onTriggered: theme.today = new Date() }
    readonly property bool snowSeason: (today.getMonth() === 11 && today.getDate() >= 20) || (today.getMonth() === 0 && today.getDate() <= 10)
    readonly property bool snow: snowMode === "always" || (snowMode === "auto" && snowSeason)

    // ── Дизайн-система «Плитка и край» ─────────────────────────────────────
    // Все системные поверхности — одна тёмная гамма, слегка подкрашенная акцентом:
    // фон (bg) → панели (surface) → приподнятые элементы (raised) → наведение (hover).
    // Каждая поверхность крепится к краю экрана; тонкая полоса акцента (edgeLine)
    // отмечает край, которым она «прикреплена».
    readonly property real tintSat: backgroundStyle === "tint" ? Math.min(0.42, accent.hslSaturation * 0.5) : 0.0
    readonly property color surface: Qt.hsla(accent.hslHue, tintSat, 0.085, 1)
    readonly property color surfaceRaised: Qt.hsla(accent.hslHue, tintSat * 0.9, 0.135, 1)
    readonly property color surfaceHover: Qt.hsla(accent.hslHue, tintSat * 0.9, 0.185, 1)
    readonly property color well: Qt.hsla(accent.hslHue, tintSat * 0.9, 0.05, 1)
    // Фон рабочей области полноэкранных приложений (PC Settings): чуть светлее well.
    readonly property color canvas: Qt.hsla(accent.hslHue, tintSat * 0.9, 0.065, 1)
    readonly property color line: Qt.rgba(1, 1, 1, 0.09)
    readonly property color lineStrong: Qt.rgba(1, 1, 1, 0.22)
    readonly property int edgeLine: 2

    readonly property color fg: "#FFFFFF"
    readonly property color dim: Qt.rgba(1, 1, 1, 0.70)
    readonly property color muted: Qt.rgba(1, 1, 1, 0.48)
    readonly property color faint: Qt.rgba(1, 1, 1, 0.14)
    readonly property color danger: "#FF8A80"
    readonly property string font: "Fira Sans"

    // Шрифтовая шкала для экрана высотой 1080 (умножается на uiScale).
    // Тонкое начертание — только в крупных заголовках; меньше label нигде.
    readonly property int typeDisplay: 42
    readonly property int typeTitle: 28
    readonly property int typeSubtitle: 20
    readonly property int typeBody: 15
    readonly property int typeLabel: 13
    // Сетка отступов 8 px
    readonly property int grid: 8

    // Движение: поверхность выезжает от своего края
    readonly property int motionFast: 150
    readonly property int motionBase: 200

    readonly property color musicColor: "#1E7B34"
    readonly property color systemColor: "#4A5A6A"
    readonly property color folderColor: Qt.darker(accent, 1.45)

    function tileColor(tile) {
        // Свой цвет плитки важнее любого автоматического выбора.
        if (tile.color) return tile.color
        if (tile.type === "app") {
            if (iconColors) {
                const app = Apps.get(tile.appId)
                const c = Icons.tileColor(app.iconName || "")
                if (c.valid) return c
            }
            return accent
        }
        if (tile.type === "music") return musicColor
        if (tile.type === "system") return systemColor
        if (tile.type === "updates") return "#2D6A8A"
        if (tile.type === "notifications") return "#0078D7"
        if (tile.type === "weather") return "#1F78C8"
        if (tile.type === "pomodoro") return Pomodoro.phase === "work" ? "#C8432B" : "#2E8B57"
        if (tile.type === "folder") return folderColor
        if (tile.type === "photos") return "#101010"
        if (tile.type === "stack") return Qt.darker(accent, 1.25)
        return accent
    }
    function iconUrl(name) { return "image://icon/" + encodeURIComponent(name || "application-x-executable") }
    // Значок может быть именем темы или готовым file://-URL из «Своего файла».
    function iconSource(value) {
        const s = String(value || "")
        if (s.startsWith("file:")) return s
        // Голый путь QML понял бы относительно qrc: превращаем его в file://-URL.
        if (s.startsWith("/")) return "file://" + s.split("/").map(encodeURIComponent).join("/")
        return iconUrl(s)
    }

    // Кривые движения Metro: резкий старт, мягкая остановка
    readonly property int easeOut: Easing.OutQuint
    readonly property int easeIn: Easing.InCubic
}
