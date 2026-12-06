import QtQuick
import QtQuick.Dialogs
import Tessera
import Tessera.Core
import "../controls"

// Персонализация: обои, цвета, плитки, звуки, снег, погода, помидор и поведение Пуска.
Flickable {
    id: page
    property real uiScale: 1
    property string reveal: ""
    signal resetLayout()

    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    function go(name) {
        if (!name) return
        let target = null
        if (name === "wallpaper") target = wpHeading
        else if (name === "weather") target = weatherHeading
        if (!target) return
        contentY = Math.max(0, Math.min(target.y - 12 * uiScale, contentHeight - height))
    }
    onRevealChanged: Qt.callLater(function() { page.go(page.reveal) })
    Component.onCompleted: if (reveal !== "") Qt.callLater(function() { page.go(page.reveal) })

    Sounds { id: sounds }

    component Thumb: Item {
        id: th
        property string label
        property bool current: false
        property alias content: box.data
        signal clicked()
        width: (body.width - 16 * page.uiScale) / 3
        height: box.height + cap.height + 4 * page.uiScale
        Rectangle {
            id: box
            width: parent.width
            height: width * 9 / 16
            color: "#000000"
            clip: true
        }
        Rectangle {
            anchors.fill: box
            color: "transparent"
            border.width: th.current ? 3 * page.uiScale : (ta.containsMouse ? 1 : 0)
            border.color: th.current ? Theme.accent : Theme.dim
        }
        Text {
            id: cap
            anchors.top: box.bottom
            anchors.topMargin: 4 * page.uiScale
            width: parent.width
            elide: Text.ElideRight
            text: th.label
            color: th.current ? Theme.fg : Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
        MouseArea { id: ta; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: th.clicked() }
        Accessible.role: Accessible.RadioButton
        Accessible.name: "Обои: " + label
        Accessible.checked: current
    }

    FileDialog {
        id: pickImage
        title: "Картинка для обоев"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: Theme.useImage(selectedFile.toString())
    }

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Heading { text: "Цвет акцента" }
        Grid {
            columns: 5
            spacing: 8 * page.uiScale
            Repeater {
                model: Theme.accents
                delegate: Rectangle {
                    required property var modelData
                    width: (body.width - 32 * page.uiScale) / 5
                    height: width
                    color: modelData.c
                    border.width: Qt.colorEqual(Theme.accent, modelData.c) ? 3 * page.uiScale : 0
                    border.color: Theme.fg
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("accent", modelData.c) }
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name
                    Accessible.checked: Qt.colorEqual(Theme.accent, modelData.c)
                }
            }
        }
        Text {
            topPadding: 8 * page.uiScale
            text: (Theme.accents.find(a => Qt.colorEqual(a.c, Theme.accent)) || { name: "" }).name
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }

        Heading { text: "Фон начального экрана" }
        Row {
            spacing: 8 * page.uiScale
            Repeater {
                model: [{ id: "tint", name: "Из акцента" }, { id: "graphite", name: "Графит" }, { id: "black", name: "Чёрный" }]
                delegate: Rectangle {
                    required property var modelData
                    width: (body.width - 16 * page.uiScale) / 3
                    height: 64 * page.uiScale
                    color: modelData.id === "black" ? "#000000" : modelData.id === "graphite" ? "#1E1E1E" : Qt.hsla(Theme.accent.hslHue, Math.min(0.62, Theme.accent.hslSaturation * 0.8), 0.12, 1)
                    border.width: Theme.backgroundStyle === modelData.id ? 3 * page.uiScale : 1
                    border.color: Theme.backgroundStyle === modelData.id ? Theme.fg : Theme.faint
                    Text {
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        anchors.margins: 8 * page.uiScale
                        text: modelData.name
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: 15 * page.uiScale
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("background", modelData.id) }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.name
                    Accessible.checked: Theme.backgroundStyle === modelData.id
                }
            }
        }
        Toggle { text: "Узор с параллаксом"; checked: Theme.pattern; onToggled: (v) => Store.set("pattern", v) }

        Heading { id: wpHeading; text: "Обои" }
        Grid {
            columns: 3
            spacing: 8 * page.uiScale
            Thumb {
                label: "Нет"
                current: Theme.wallpaper === "none"
                content: Rectangle { anchors.fill: parent; color: Theme.bg }
                onClicked: Store.set("wallpaper", "none")
            }
            Thumb {
                label: Theme.wallpaperImage ? "Картинка" : "Картинка…"
                current: Theme.wallpaper === "image"
                content: [
                    Image {
                        anchors.fill: parent
                        visible: Theme.wallpaperImage !== ""
                        source: Theme.wallpaperImage ? "file://" + Theme.wallpaperImage : ""
                        sourceSize.width: 240
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    },
                    Text {
                        anchors.centerIn: parent
                        visible: Theme.wallpaperImage === ""
                        text: "+"
                        color: Theme.dim
                        font.family: Theme.font
                        font.weight: Font.Light
                        font.pixelSize: 34 * page.uiScale
                    }
                ]
                onClicked: { if (Theme.wallpaperImage) Store.set("wallpaper", "image"); else pickImage.open() }
            }
            Repeater {
                model: [{ id: "mountains", name: "Горы" }, { id: "city", name: "Ночной город" }, { id: "forest", name: "Зимний лес" }]
                delegate: Thumb {
                    required property var modelData
                    label: modelData.name
                    current: Theme.wallpaper === "pixel" && Theme.pixelScene === modelData.id
                    content: Image {
                        anchors.fill: parent
                        source: "image://pixelart/" + modelData.id + "/" + Theme.pixelSeed + "?accent=" + encodeURIComponent(Theme.accent)
                        sourceSize: Qt.size(320, 180)
                        smooth: false
                        asynchronous: true
                    }
                    onClicked: { Store.set("pixelScene", modelData.id); Store.set("wallpaper", "pixel") }
                }
            }
            Thumb {
                label: "Живой ASCII"
                current: Theme.wallpaper === "ascii"
                content: Text {
                    anchors.fill: parent
                    anchors.margins: 4 * page.uiScale
                    text: " .:-=+*#%@\n.:-=+*#%@%\n:-=+*#%@%#\n-=+*#%@%#*"
                    color: Theme.accent
                    font.family: "monospace"
                    font.pixelSize: 13 * page.uiScale
                    lineHeight: 0.9
                    clip: true
                }
                onClicked: Store.set("wallpaper", "ascii")
            }
        }
        Flow {
            width: body.width
            topPadding: 10 * page.uiScale
            spacing: 8 * page.uiScale
            MetroButton { uiScale: page.uiScale; text: "Выбрать картинку…"; onClicked: pickImage.open() }
            MetroButton {
                uiScale: page.uiScale
                visible: Theme.wallpaper === "pixel" || (Theme.wallpaper === "ascii" && Theme.asciiSource === "pixel")
                text: "Другой вариант"
                onClicked: Store.set("pixelSeed", Math.floor(Math.random() * 100000))
            }
        }
        Text {
            visible: Theme.recentWallpapers.length > 0
            topPadding: 12 * page.uiScale
            bottomPadding: 6 * page.uiScale
            text: "Последние"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Row {
            visible: Theme.recentWallpapers.length > 0
            spacing: 6 * page.uiScale
            Repeater {
                model: Theme.recentWallpapers
                delegate: Rectangle {
                    required property string modelData
                    readonly property bool on: Theme.wallpaper === "image" && Theme.wallpaperImage === modelData
                    width: (body.width - 30 * page.uiScale) / 6
                    height: width * 0.75
                    color: "#000000"
                    Image {
                        anchors.fill: parent
                        source: "file://" + modelData
                        sourceSize.width: 120
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }
                    Rectangle { anchors.fill: parent; color: "transparent"; border.width: parent.on ? 3 * page.uiScale : 0; border.color: Theme.accent }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Theme.useImage(modelData) }
                    Accessible.role: Accessible.Button
                    Accessible.name: "Обои: " + modelData.split("/").pop()
                }
            }
        }
        Text {
            width: body.width
            topPadding: 8 * page.uiScale
            wrapMode: Text.WordWrap
            text: "Картинку можно просто перетащить на Пуск."
            color: Qt.rgba(1, 1, 1, 0.4)
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
        Column {
            visible: Theme.wallpaper === "ascii"
            width: body.width
            topPadding: 10 * page.uiScale
            spacing: 8 * page.uiScale
            Text { text: "Из чего рисовать"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 15 * page.uiScale }
            Choice {
                uiScale: page.uiScale
                options: [{ id: "pixel", name: "Пиксель-арт" }, { id: "image", name: "Картинка" }]
                value: Theme.asciiSource
                onPicked: (id) => Store.set("asciiSource", id)
            }
            Text { text: "Стиль"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 15 * page.uiScale }
            Choice {
                uiScale: page.uiScale
                options: [{ id: "dots", name: "Точки" }, { id: "plain", name: "Символы" }, { id: "dense", name: "Плотно" }]
                value: Theme.asciiStyle
                onPicked: (id) => Store.set("asciiStyle", id)
            }
        }

        Heading { text: "Плитки" }
        Text { text: "Стиль плиток"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 15 * page.uiScale; bottomPadding: 4 * page.uiScale }
        Choice {
            uiScale: page.uiScale
            options: [{ id: "flat", name: "Обычный" }, { id: "glass", name: "Стекло" }]
            value: Theme.tileStyle
            onPicked: (id) => Store.set("tileStyle", id)
        }
        Text {
            visible: Theme.tileStyle === "glass" && Theme.wallpaper === "none"
            width: body.width
            wrapMode: Text.WordWrap
            topPadding: 4 * page.uiScale
            text: "Стекло лучше всего смотрится на обоях — выберите картинку или пиксель-арт."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
        Toggle { text: "Цвет плитки по иконке приложения"; checked: Theme.iconColors; onToggled: (v) => Store.set("iconColors", v) }
        Toggle { text: "Больше плиток на экране"; checked: Theme.moreTiles; onToggled: (v) => Store.set("moreTiles", v) }
        Toggle {
            visible: AudioLevel.available
            text: "Пуск под музыку: плитки слегка дышат в такт тому, что играет"
            checked: Theme.musicPulse
            onToggled: (v) => Store.set("musicPulse", v)
        }
        Toggle { text: "Стена плиток: плитки переворачиваются волнами, когда Пуск простаивает"; checked: Store.settings.tileWall !== false; onToggled: (v) => Store.set("tileWall", v) }

        Heading { text: "Снег" }
        Choice {
            uiScale: page.uiScale
            options: [{ id: "auto", name: "20 дек — 10 янв" }, { id: "always", name: "Всегда" }, { id: "off", name: "Выключен" }]
            value: Theme.snowMode
            onPicked: (id) => Store.set("snow", id)
        }

        Heading { text: "Звуки" }
        Toggle { text: "Звуки интерфейса"; checked: Store.settings.sounds !== false; onToggled: (v) => Store.set("sounds", v) }
        Slider {
            uiScale: page.uiScale
            visible: Store.settings.sounds !== false
            value: Store.settings.soundVolume !== undefined ? Store.settings.soundVolume : 0.5
            onMoved: (v) => Store.set("soundVolume", v)
            Accessible.name: "Громкость звуков"
        }
        Repeater {
            model: [{ id: "start-open", name: "Открытие Пуска" }, { id: "launch", name: "Запуск приложения" }, { id: "click", name: "Нажатие на плитку" },
                    { id: "apps", name: "Все приложения" }, { id: "edit", name: "Режим правки" }]
            delegate: Item {
                required property var modelData
                visible: Store.settings.sounds !== false
                width: body.width
                height: 40 * page.uiScale
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.name
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: 16 * page.uiScale
                }
                RoundButton {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    size: 30 * page.uiScale
                    glyph: "M9 7l8 5-8 5z"
                    accessibleName: "Послушать: " + modelData.name
                    onClicked: sounds.preview(modelData.id)
                }
            }
        }

        Heading { id: weatherHeading; text: "Погода" }
        Row {
            width: body.width
            spacing: 8 * page.uiScale
            Rectangle {
                width: body.width - findBtn.width - 8 * page.uiScale
                height: 38 * page.uiScale
                color: "#FFFFFF"
                TextInput {
                    id: cityInput
                    anchors.fill: parent
                    anchors.leftMargin: 10 * page.uiScale
                    anchors.rightMargin: 10 * page.uiScale
                    verticalAlignment: TextInput.AlignVCenter
                    text: Weather.place ? Weather.place.name : ""
                    color: "#000000"
                    clip: true
                    font.family: Theme.font
                    font.pixelSize: 16 * page.uiScale
                    onAccepted: findBtn.clicked()
                    Accessible.name: "Город для погоды"
                    Text {
                        visible: !parent.text && !parent.activeFocus
                        anchors.verticalCenter: parent.verticalCenter
                        text: "Город, например Казань"
                        color: "#888888"
                        font: parent.font
                    }
                }
            }
            MetroButton {
                id: findBtn
                uiScale: page.uiScale
                text: "Найти"
                onClicked: { weatherStatus.text = "Ищу…"; Weather.setCity(cityInput.text, (ok, msg) => weatherStatus.text = ok ? msg : msg) }
            }
        }
        Text {
            id: weatherStatus
            topPadding: 6 * page.uiScale
            width: body.width
            text: Weather.place ? Weather.place.name + (Weather.place.country ? ", " + Weather.place.country : "") : "Данные — Open-Meteo, без регистрации"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }

        Heading { text: "Помидор" }
        Text { text: "Работа, минут"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 15 * page.uiScale; bottomPadding: 4 * page.uiScale }
        Choice {
            uiScale: page.uiScale
            options: [{ id: "15", name: "15" }, { id: "25", name: "25" }, { id: "45", name: "45" }, { id: "50", name: "50" }]
            value: String(Pomodoro.workMin)
            onPicked: (id) => Store.set("pomodoroWork", Number(id))
        }
        Text { text: "Перерыв, минут"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 15 * page.uiScale; topPadding: 8 * page.uiScale; bottomPadding: 4 * page.uiScale }
        Choice {
            uiScale: page.uiScale
            options: [{ id: "5", name: "5" }, { id: "10", name: "10" }, { id: "15", name: "15" }]
            value: String(Pomodoro.breakMin)
            onPicked: (id) => Store.set("pomodoroBreak", Number(id))
        }

        Heading { text: "Поведение" }
        Toggle { text: "Экран ожидания при простое (часы, музыка, погода; это не блокировка)"; checked: Theme.glanceEnabled; onToggled: (v) => Store.set("glanceEnabled", v) }
        Choice {
            uiScale: page.uiScale
            visible: Theme.glanceEnabled
            options: [{ id: "1", name: "1 мин" }, { id: "3", name: "3 мин" }, { id: "5", name: "5 мин" }, { id: "10", name: "10 мин" }]
            value: String(Theme.glanceMinutes)
            onPicked: (id) => Store.set("glanceMinutes", Number(id))
        }
        Toggle { text: "Панель задач (в сеансе Tessera)"; checked: Theme.taskbar; onToggled: (v) => Store.set("taskbar", v) }
        Toggle { text: "Прятать Пуск после запуска приложения"; checked: Store.settings.hideAfterLaunch !== false; onToggled: (v) => Store.set("hideAfterLaunch", v) }

        Heading { text: "Начальный экран" }
        MetroButton {
            uiScale: page.uiScale
            text: "Вернуть плитки по умолчанию"
            onClicked: page.resetLayout()
        }
        Text {
            topPadding: 30 * page.uiScale
            width: body.width
            wrapMode: Text.WordWrap
            text: "Tessera " + Shell.version + "\nРаскладка: " + Store.path
            color: Qt.rgba(1, 1, 1, 0.4)
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }
    }
}
