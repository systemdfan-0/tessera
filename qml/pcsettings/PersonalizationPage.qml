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
    property string weatherNote: ""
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
        property real cellWidth: 0
        property alias content: box.data
        signal clicked()
        width: cellWidth
        height: box.height + cap.height + 4 * page.uiScale
        Rectangle {
            id: box
            width: parent.width
            height: width * 9 / 16
            color: Theme.well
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
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Heading { uiScale: page.uiScale; text: "Цвет акцента" }
        SettingsCard {
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: accentColumn.height + 40 * page.uiScale
                Column {
                    id: accentColumn
                    x: 20 * page.uiScale
                    y: 20 * page.uiScale
                    spacing: 10 * page.uiScale
                    Grid {
                        columns: 10
                        spacing: 8 * page.uiScale
                        Repeater {
                            model: Theme.accents
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool on: Qt.colorEqual(Theme.accent, modelData.c)
                                width: 34 * page.uiScale
                                height: 34 * page.uiScale
                                color: modelData.c
                                border.width: on ? 3 * page.uiScale : 0
                                border.color: Theme.fg
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: Store.set("accent", modelData.c)
                                }
                                Accessible.role: Accessible.Button
                                Accessible.name: modelData.name
                                Accessible.checked: on
                            }
                        }
                    }
                    Text {
                        text: "Сейчас: " + ((Theme.accents.find(a => Qt.colorEqual(a.c, Theme.accent)) || { name: "" }).name)
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                    }
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Фон начального экрана" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Фон"
                description: "Цвет подложки начального экрана"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [
                        { id: "tint", name: "Из акцента" },
                        { id: "graphite", name: "Графит" },
                        { id: "black", name: "Чёрный" }
                    ]
                    value: Theme.backgroundStyle
                    onPicked: (id) => Store.set("background", id)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Узор с параллаксом"
                description: "Лёгкие волны на фоне начального экрана"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.pattern
                    onToggled: (v) => Store.set("pattern", v)
                }
            }
        }

        Heading { id: wpHeading; uiScale: page.uiScale; text: "Обои" }
        SettingsCard {
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: wpColumn.height + 40 * page.uiScale
                Column {
                    id: wpColumn
                    x: 20 * page.uiScale
                    y: 20 * page.uiScale
                    width: parent.width - 40 * page.uiScale
                    spacing: 16 * page.uiScale
                    Grid {
                        id: wpGrid
                        width: parent.width
                        columns: 3
                        spacing: 12 * page.uiScale
                        Thumb {
                            label: "Нет"
                            cellWidth: (wpGrid.width - 2 * wpGrid.spacing) / 3
                            current: Theme.wallpaper === "none"
                            content: Rectangle { anchors.fill: parent; color: Theme.bg }
                            onClicked: Store.set("wallpaper", "none")
                        }
                        Thumb {
                            label: Theme.wallpaperImage ? "Картинка" : "Картинка…"
                            cellWidth: (wpGrid.width - 2 * wpGrid.spacing) / 3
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
                                cellWidth: (wpGrid.width - 2 * wpGrid.spacing) / 3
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
                            cellWidth: (wpGrid.width - 2 * wpGrid.spacing) / 3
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
                        width: parent.width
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
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: "Картинку можно просто перетащить на Пуск."
                        color: Theme.muted
                        font.family: Theme.font
                        font.pixelSize: 13 * page.uiScale
                    }
                }
            }
        }
        SettingsCard {
            visible: Theme.wallpaper === "ascii"
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Из чего рисовать"
                description: "Основа для живых символов"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "pixel", name: "Пиксель-арт" }, { id: "image", name: "Картинка" }]
                    value: Theme.asciiSource
                    onPicked: (id) => Store.set("asciiSource", id)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Стиль"
                description: "Насколько плотным будет узор"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "dots", name: "Точки" }, { id: "plain", name: "Символы" }, { id: "dense", name: "Плотно" }]
                    value: Theme.asciiStyle
                    onPicked: (id) => Store.set("asciiStyle", id)
                }
            }
        }
        SettingsCard {
            visible: Theme.recentWallpapers.length > 0
            uiScale: page.uiScale
            Item {
                width: parent.width
                height: recentColumn.height + 32 * page.uiScale
                Column {
                    id: recentColumn
                    x: 20 * page.uiScale
                    y: 16 * page.uiScale
                    width: parent.width - 40 * page.uiScale
                    spacing: 8 * page.uiScale
                    Text {
                        text: "Последние"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                    }
                    Row {
                        width: parent.width
                        spacing: 6 * page.uiScale
                        Repeater {
                            model: Theme.recentWallpapers
                            delegate: Rectangle {
                                required property string modelData
                                readonly property bool on: Theme.wallpaper === "image" && Theme.wallpaperImage === modelData
                                width: (recentColumn.width - 5 * 6 * page.uiScale) / 6
                                height: width * 0.75
                                color: Theme.well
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
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Плитки" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Стиль плиток"
                description: Theme.tileStyle === "glass" && Theme.wallpaper === "none"
                    ? "Стекло лучше смотрится на обоях"
                    : "Внешний вид плиток на начальном экране"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "flat", name: "Обычный" }, { id: "glass", name: "Стекло" }]
                    value: Theme.tileStyle
                    onPicked: (id) => Store.set("tileStyle", id)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Цвет плитки по иконке приложения"
                description: "Подложка подстраивается под значок"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.iconColors
                    onToggled: (v) => Store.set("iconColors", v)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Больше плиток на экране"
                description: "Уменьшает размер плиток, чтобы поместилось больше"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.moreTiles
                    onToggled: (v) => Store.set("moreTiles", v)
                }
            }
            SettingRow {
                visible: AudioLevel.available
                uiScale: page.uiScale
                title: "Пуск под музыку"
                description: "Плитки слегка дышат в такт тому, что играет"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.musicPulse
                    onToggled: (v) => Store.set("musicPulse", v)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Стена плиток"
                description: "Плитки переворачиваются волнами, когда Пуск простаивает"
                Toggle {
                    uiScale: page.uiScale
                    checked: Store.settings.tileWall !== false
                    onToggled: (v) => Store.set("tileWall", v)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Снег" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Снег на экране"
                description: "С 20 декабря по 10 января по умолчанию"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "auto", name: "20 дек — 10 янв" }, { id: "always", name: "Всегда" }, { id: "off", name: "Выключен" }]
                    value: Theme.snowMode
                    onPicked: (id) => Store.set("snow", id)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Звуки" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Звуки интерфейса"
                description: "Щелчки, переходы и открытие Пуска"
                Toggle {
                    uiScale: page.uiScale
                    checked: Store.settings.sounds !== false
                    onToggled: (v) => Store.set("sounds", v)
                }
            }
            SettingRow {
                visible: Store.settings.sounds !== false
                uiScale: page.uiScale
                title: "Громкость звуков"
                description: "Общая громкость эффектов оболочки"
                Slider {
                    uiScale: page.uiScale
                    width: 240 * page.uiScale
                    value: Store.settings.soundVolume !== undefined ? Store.settings.soundVolume : 0.5
                    onMoved: (v) => Store.set("soundVolume", v)
                    Accessible.name: "Громкость звуков"
                }
            }
            Repeater {
                model: [{ id: "start-open", name: "Открытие Пуска" }, { id: "launch", name: "Запуск приложения" }, { id: "click", name: "Нажатие на плитку" },
                        { id: "apps", name: "Все приложения" }, { id: "edit", name: "Режим правки" }]
                delegate: SettingRow {
                    required property var modelData
                    visible: Store.settings.sounds !== false
                    uiScale: page.uiScale
                    title: modelData.name
                    MetroButton {
                        uiScale: page.uiScale
                        text: "Прослушать"
                        onClicked: sounds.preview(modelData.id)
                    }
                }
            }
        }

        Heading { id: weatherHeading; uiScale: page.uiScale; text: "Погода" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Город"
                description: page.weatherNote !== ""
                    ? page.weatherNote
                    : (Weather.place
                       ? Weather.place.name + (Weather.place.country ? ", " + Weather.place.country : "")
                       : "Open-Meteo, без регистрации")
                Row {
                    spacing: 8 * page.uiScale
                    Rectangle {
                        width: 220 * page.uiScale
                        height: 36 * page.uiScale
                        color: Theme.well
                        border.width: 1
                        border.color: cityInput.activeFocus ? Theme.accent : Theme.lineStrong
                        TextInput {
                            id: cityInput
                            anchors.fill: parent
                            anchors.leftMargin: 10 * page.uiScale
                            anchors.rightMargin: 10 * page.uiScale
                            verticalAlignment: TextInput.AlignVCenter
                            text: Weather.place ? Weather.place.name : ""
                            color: Theme.fg
                            clip: true
                            font.family: Theme.font
                            font.pixelSize: 15 * page.uiScale
                            onAccepted: findBtn.clicked()
                            Accessible.name: "Город для погоды"
                            Text {
                                visible: !parent.text && !parent.activeFocus
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Город, например Казань"
                                color: Theme.muted
                                font: parent.font
                            }
                        }
                    }
                    MetroButton {
                        id: findBtn
                        uiScale: page.uiScale
                        text: "Найти"
                        onClicked: {
                            page.weatherNote = "Ищу…"
                            Weather.setCity(cityInput.text, (ok, msg) => page.weatherNote = msg)
                        }
                    }
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Помидор" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Работа, минут"
                description: "Длительность рабочего интервала"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "15", name: "15" }, { id: "25", name: "25" }, { id: "45", name: "45" }, { id: "50", name: "50" }]
                    value: String(Pomodoro.workMin)
                    onPicked: (id) => Store.set("pomodoroWork", Number(id))
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Перерыв, минут"
                description: "Отдых между рабочими интервалами"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "5", name: "5" }, { id: "10", name: "10" }, { id: "15", name: "15" }]
                    value: String(Pomodoro.breakMin)
                    onPicked: (id) => Store.set("pomodoroBreak", Number(id))
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Поведение" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Экран ожидания при простое"
                description: "Часы, музыка и погода; это не блокировка"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.glanceEnabled
                    onToggled: (v) => Store.set("glanceEnabled", v)
                }
            }
            SettingRow {
                visible: Theme.glanceEnabled
                uiScale: page.uiScale
                title: "Начинать через"
                description: "Сколько ждать без действий"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [{ id: "1", name: "1 мин" }, { id: "3", name: "3 мин" }, { id: "5", name: "5 мин" }, { id: "10", name: "10 мин" }]
                    value: String(Theme.glanceMinutes)
                    onPicked: (id) => Store.set("glanceMinutes", Number(id))
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Панель задач (в сеансе Tessera)"
                description: "Полоса внизу экрана с запущенными приложениями"
                Toggle {
                    uiScale: page.uiScale
                    checked: Theme.taskbar
                    onToggled: (v) => Store.set("taskbar", v)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Прятать Пуск после запуска приложения"
                description: "Начальный экран сразу уступает место программе"
                Toggle {
                    uiScale: page.uiScale
                    checked: Store.settings.hideAfterLaunch !== false
                    onToggled: (v) => Store.set("hideAfterLaunch", v)
                }
            }
        }

        Heading { uiScale: page.uiScale; text: "Начальный экран" }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Раскладка плиток"
                description: "Вернуть плитки в исходном порядке"
                MetroButton {
                    uiScale: page.uiScale
                    text: "Вернуть плитки по умолчанию"
                    onClicked: page.resetLayout()
                }
            }
        }
        Text {
            topPadding: 24 * page.uiScale
            width: body.width
            wrapMode: Text.WordWrap
            text: "Tessera " + Shell.version + " · Раскладка: " + Store.path
            color: Theme.muted
            font.family: Theme.font
            font.pixelSize: 13 * page.uiScale
        }
    }
}
