import QtQuick
import QtQuick.Shapes
import QtQuick.Dialogs
import Tessera
import Tessera.Core

// Персонализация: выезжает справа, как панель «Параметры» в Windows 8
Rectangle {
    id: pane
    property real uiScale: 1
    property bool confirmReset: false
    signal close()
    signal reset()
    signal playSound(string name)
    // Прокрутить к разделу «Обои» (из меню фона Пуска)
    function showWeather() { scroller.contentY = Math.min(weatherHeading.y, Math.max(0, scroller.contentHeight - scroller.height)); cityInput.forceActiveFocus() }
    function showWallpaper() { scroller.contentY = Math.min(wpHeading.y, Math.max(0, scroller.contentHeight - scroller.height)) }

    // Миниатюра обоев: 16:9, подпись снизу, выбранная — в рамке акцента
    component Thumb: Item {
        id: th
        property string label
        property bool current: false
        property alias content: box.data
        signal clicked()
        width: (body.width - 16 * pane.uiScale) / 3
        height: box.height + cap.height + 4 * pane.uiScale
        Rectangle {
            id: box
            width: parent.width; height: width * 9 / 16
            color: "#000000"
            clip: true
        }
        Rectangle {
            anchors.fill: box
            color: "transparent"
            border.width: th.current ? 3 * pane.uiScale : (ta.containsMouse ? 1 : 0)
            border.color: th.current ? Theme.accent : Theme.dim
        }
        Text {
            id: cap
            anchors.top: box.bottom; anchors.topMargin: 4 * pane.uiScale
            width: parent.width
            elide: Text.ElideRight
            text: th.label
            color: th.current ? Theme.fg : Theme.dim
            font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
        }
        MouseArea { id: ta; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: th.clicked() }
        Accessible.role: Accessible.RadioButton
        Accessible.name: "Обои: " + label
        Accessible.checked: current
    }
    color: "#1D1D1D"

    MouseArea { anchors.fill: parent }

    component Toggle: Item {
        id: tg
        property string text
        property bool checked
        signal toggled(bool v)
        width: parent ? parent.width : 300
        height: 56 * pane.uiScale
        Text {
            anchors.left: parent.left
            anchors.right: sw.left
            anchors.rightMargin: 12 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            text: tg.text
            wrapMode: Text.WordWrap
            color: Theme.fg
            font.family: Theme.font; font.pixelSize: 15 * pane.uiScale
        }
        // переключатель Metro: прямоугольник с бегунком
        Rectangle {
            id: sw
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 50 * pane.uiScale; height: 20 * pane.uiScale
            color: "transparent"
            border.width: 2 * pane.uiScale
            border.color: Theme.fg
            Rectangle {
                x: 4 * pane.uiScale; y: 4 * pane.uiScale
                height: parent.height - 8 * pane.uiScale
                width: tg.checked ? parent.width - 8 * pane.uiScale - 12 * pane.uiScale : 0
                color: Theme.accent
                Behavior on width { NumberAnimation { duration: 160 } }
            }
            Rectangle {
                width: 12 * pane.uiScale; height: 26 * pane.uiScale
                anchors.verticalCenter: parent.verticalCenter
                x: tg.checked ? parent.width - width : 0
                color: Theme.fg
                Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            }
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tg.toggled(!tg.checked) }
    }

    // Выбор одного варианта из нескольких: ряд плашек
    component Choice: Row {
        id: ch
        property var options: []
        property string value
        signal picked(string id)
        spacing: 8 * pane.uiScale
        Repeater {
            model: ch.options
            delegate: Rectangle {
                required property var modelData
                readonly property bool on: ch.value === modelData.id
                width: (body.width - (ch.options.length - 1) * ch.spacing) / ch.options.length
                height: 40 * pane.uiScale
                color: on ? Theme.accent : "transparent"
                border.width: on ? 0 : 1
                border.color: Theme.faint
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 8 * pane.uiScale
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: modelData.name; color: Theme.fg
                    font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: ch.picked(modelData.id) }
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.name
                Accessible.checked: on
            }
        }
    }

    component Button: Rectangle {
        id: btn
        property string text
        signal clicked()
        width: btnText.implicitWidth + 32 * pane.uiScale
        height: 38 * pane.uiScale
        color: btnArea.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
        border.width: 2 * pane.uiScale
        border.color: Theme.fg
        Text { id: btnText; anchors.centerIn: parent; text: btn.text; color: Theme.fg; font.family: Theme.font; font.pixelSize: 14 * pane.uiScale }
        MouseArea { id: btnArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
        Accessible.role: Accessible.Button
        Accessible.name: text
    }

    // Ползунок Metro: тонкая полоса и прямоугольный бегунок
    component Slider: Item {
        id: sl
        property real value: 0.5
        signal moved(real v)
        width: body.width
        height: 36 * pane.uiScale
        Rectangle { id: track; anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 6 * pane.uiScale; color: Theme.faint }
        Rectangle { anchors.verticalCenter: parent.verticalCenter; width: sl.value * parent.width; height: 6 * pane.uiScale; color: Theme.accent }
        Rectangle {
            x: sl.value * (parent.width - width)
            anchors.verticalCenter: parent.verticalCenter
            width: 12 * pane.uiScale; height: 26 * pane.uiScale; color: Theme.fg
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            function at(x) { sl.moved(Math.round(Math.max(0, Math.min(1, x / width)) * 20) / 20) }
            onPressed: (m) => at(m.x)
            onPositionChanged: (m) => { if (pressed) at(m.x) }
        }
        Accessible.role: Accessible.Slider
    }

    FileDialog {
        id: pickImage
        title: "Картинка для обоев"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: Theme.useImage(selectedFile.toString())
    }

    component Heading: Text {
        width: parent ? parent.width : 300
        topPadding: 18 * pane.uiScale
        bottomPadding: 6 * pane.uiScale
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.DemiBold; font.pixelSize: 16 * pane.uiScale
    }

    // Шапка в цвет акцента
    Rectangle {
        id: head
        width: parent.width
        height: 86 * pane.uiScale
        color: Theme.accent
        Behavior on color { ColorAnimation { duration: 300 } }
        RoundButton {
            x: 22 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            size: 32 * pane.uiScale
            glyph: "M14 6l-6 6 6 6"
            accessibleName: "Назад"
            onClicked: pane.close()
        }
        Text {
            x: 72 * pane.uiScale
            anchors.verticalCenter: parent.verticalCenter
            text: "Персонализация"
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 28 * pane.uiScale
        }
    }

    Flickable {
        id: scroller
        anchors.top: head.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        contentHeight: body.height + 40 * pane.uiScale
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Behavior on contentY { NumberAnimation { duration: 380; easing.type: Theme.easeOut } }

        Column {
            id: body
            x: 28 * pane.uiScale
            width: parent.width - 56 * pane.uiScale
            topPadding: 8 * pane.uiScale

            Heading { text: "Цвет акцента" }
            Grid {
                columns: 5
                spacing: 8 * pane.uiScale
                Repeater {
                    model: Theme.accents
                    delegate: Rectangle {
                        required property var modelData
                        width: (body.width - 32 * pane.uiScale) / 5
                        height: width
                        color: modelData.c
                        border.width: Qt.colorEqual(Theme.accent, modelData.c) ? 3 * pane.uiScale : 0
                        border.color: Theme.fg
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("accent", modelData.c) }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.name
                    }
                }
            }
            Text {
                topPadding: 8 * pane.uiScale
                text: (Theme.accents.find(a => Qt.colorEqual(a.c, Theme.accent)) || { name: "" }).name
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
            }

            Heading { text: "Фон начального экрана" }
            Row {
                spacing: 8 * pane.uiScale
                Repeater {
                    model: [{ id: "tint", name: "Из акцента" }, { id: "graphite", name: "Графит" }, { id: "black", name: "Чёрный" }]
                    delegate: Rectangle {
                        required property var modelData
                        width: (body.width - 16 * pane.uiScale) / 3
                        height: 64 * pane.uiScale
                        color: modelData.id === "black" ? "#000000" : modelData.id === "graphite" ? "#1E1E1E" : Qt.hsla(Theme.accent.hslHue, Math.min(0.62, Theme.accent.hslSaturation * 0.8), 0.12, 1)
                        border.width: Theme.backgroundStyle === modelData.id ? 3 * pane.uiScale : 1
                        border.color: Theme.backgroundStyle === modelData.id ? Theme.fg : Theme.faint
                        Text {
                            anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 8 * pane.uiScale
                            text: modelData.name; color: Theme.fg
                            font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Store.set("background", modelData.id) }
                    }
                }
            }
            Toggle { text: "Узор с параллаксом"; checked: Theme.pattern; onToggled: (v) => Store.set("pattern", v) }

            Heading { id: wpHeading; text: "Обои" }
            Grid {
                columns: 3
                spacing: 8 * pane.uiScale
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
                            text: "+"; color: Theme.dim
                            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 34 * pane.uiScale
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
                        anchors.margins: 4 * pane.uiScale
                        text: " .:-=+*#%@\n.:-=+*#%@%\n:-=+*#%@%#\n-=+*#%@%#*"
                        color: Theme.accent
                        font.family: "monospace"; font.pixelSize: 11 * pane.uiScale
                        lineHeight: 0.9
                        clip: true
                    }
                    onClicked: Store.set("wallpaper", "ascii")
                }
            }
            Flow {
                width: body.width
                topPadding: 10 * pane.uiScale
                spacing: 8 * pane.uiScale
                Button { text: "Выбрать картинку…"; onClicked: pickImage.open() }
                Button {
                    visible: Theme.wallpaper === "pixel" || (Theme.wallpaper === "ascii" && Theme.asciiSource === "pixel")
                    text: "Другой вариант"
                    onClicked: Store.set("pixelSeed", Math.floor(Math.random() * 100000))
                }
            }
            Text {
                visible: Theme.recentWallpapers.length > 0
                topPadding: 12 * pane.uiScale
                bottomPadding: 6 * pane.uiScale
                text: "Последние"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
            }
            Row {
                visible: Theme.recentWallpapers.length > 0
                spacing: 6 * pane.uiScale
                Repeater {
                    model: Theme.recentWallpapers
                    delegate: Rectangle {
                        required property string modelData
                        readonly property bool on: Theme.wallpaper === "image" && Theme.wallpaperImage === modelData
                        width: (body.width - 30 * pane.uiScale) / 6
                        height: width * 0.75
                        color: "#000000"
                        Image {
                            anchors.fill: parent
                            source: "file://" + modelData
                            sourceSize.width: 120
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }
                        Rectangle { anchors.fill: parent; color: "transparent"; border.width: parent.on ? 3 * pane.uiScale : 0; border.color: Theme.accent }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Theme.useImage(modelData) }
                        Accessible.role: Accessible.Button
                        Accessible.name: "Обои: " + modelData.split("/").pop()
                    }
                }
            }
            Text {
                width: body.width
                topPadding: 8 * pane.uiScale
                wrapMode: Text.WordWrap
                text: "Картинку можно просто перетащить на Пуск."
                color: Qt.rgba(1, 1, 1, 0.4)
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }
            Column {
                visible: Theme.wallpaper === "ascii"
                width: body.width
                topPadding: 10 * pane.uiScale
                spacing: 8 * pane.uiScale
                Text { text: "Из чего рисовать"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale }
                Choice {
                    options: [{ id: "pixel", name: "Пиксель-арт" }, { id: "image", name: "Картинка" }]
                    value: Theme.asciiSource
                    onPicked: (id) => Store.set("asciiSource", id)
                }
                Text { text: "Стиль"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale }
                Choice {
                    options: [{ id: "dots", name: "Точки" }, { id: "plain", name: "Символы" }, { id: "dense", name: "Плотно" }]
                    value: Theme.asciiStyle
                    onPicked: (id) => Store.set("asciiStyle", id)
                }
            }

            Heading { text: "Снег" }
            Choice {
                options: [{ id: "auto", name: "20 дек — 10 янв" }, { id: "always", name: "Всегда" }, { id: "off", name: "Выключен" }]
                value: Theme.snowMode
                onPicked: (id) => Store.set("snow", id)
            }

            Heading { text: "Звуки" }
            Toggle { text: "Звуки интерфейса"; checked: Store.settings.sounds !== false; onToggled: (v) => Store.set("sounds", v) }
            Slider {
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
                    height: 40 * pane.uiScale
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name; color: Theme.fg
                        font.family: Theme.font; font.pixelSize: 14 * pane.uiScale
                    }
                    RoundButton {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        size: 30 * pane.uiScale
                        glyph: "M9 7l8 5-8 5z"
                        accessibleName: "Послушать: " + modelData.name
                        onClicked: pane.playSound(modelData.id)
                    }
                }
            }

            Heading { id: weatherHeading; text: "Погода" }
            Row {
                width: body.width
                spacing: 8 * pane.uiScale
                Rectangle {
                    width: body.width - findBtn.width - 8 * pane.uiScale
                    height: 38 * pane.uiScale
                    color: "#FFFFFF"
                    TextInput {
                        id: cityInput
                        anchors.fill: parent
                        anchors.leftMargin: 10 * pane.uiScale; anchors.rightMargin: 10 * pane.uiScale
                        verticalAlignment: TextInput.AlignVCenter
                        text: Weather.place ? Weather.place.name : ""
                        color: "#000000"
                        clip: true
                        font.family: Theme.font; font.pixelSize: 14 * pane.uiScale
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
                Button {
                    id: findBtn
                    text: "Найти"
                    onClicked: { weatherStatus.text = "Ищу…"; Weather.setCity(cityInput.text, (ok, msg) => weatherStatus.text = ok ? msg : msg) }
                }
            }
            Text {
                id: weatherStatus
                topPadding: 6 * pane.uiScale
                width: body.width
                text: Weather.place ? Weather.place.name + (Weather.place.country ? ", " + Weather.place.country : "") : "Данные — Open-Meteo, без регистрации"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }

            Heading { text: "Помидор" }
            Text { text: "Работа, минут"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; bottomPadding: 4 * pane.uiScale }
            Choice {
                options: [{ id: "15", name: "15" }, { id: "25", name: "25" }, { id: "45", name: "45" }, { id: "50", name: "50" }]
                value: String(Pomodoro.workMin)
                onPicked: (id) => Store.set("pomodoroWork", Number(id))
            }
            Text { text: "Перерыв, минут"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; topPadding: 8 * pane.uiScale; bottomPadding: 4 * pane.uiScale }
            Choice {
                options: [{ id: "5", name: "5" }, { id: "10", name: "10" }, { id: "15", name: "15" }]
                value: String(Pomodoro.breakMin)
                onPicked: (id) => Store.set("pomodoroBreak", Number(id))
            }

            Heading { text: "Плитки" }
            Text { text: "Стиль плиток"; color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; bottomPadding: 4 * pane.uiScale }
            Choice {
                options: [{ id: "flat", name: "Обычный" }, { id: "glass", name: "Стекло" }]
                value: Theme.tileStyle
                onPicked: (id) => Store.set("tileStyle", id)
            }
            Text {
                visible: Theme.tileStyle === "glass" && Theme.wallpaper === "none"
                width: body.width; wrapMode: Text.WordWrap; topPadding: 4 * pane.uiScale
                text: "Стекло лучше всего смотрится на обоях — выберите картинку или пиксель-арт."
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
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

            Heading { text: "Поведение" }
            Toggle { text: "Экран ожидания при простое (часы, музыка, погода; это не блокировка)"; checked: Theme.glanceEnabled; onToggled: (v) => Store.set("glanceEnabled", v) }
            Choice {
                visible: Theme.glanceEnabled
                options: [{ id: "1", name: "1 мин" }, { id: "3", name: "3 мин" }, { id: "5", name: "5 мин" }, { id: "10", name: "10 мин" }]
                value: String(Theme.glanceMinutes)
                onPicked: (id) => Store.set("glanceMinutes", Number(id))
            }
            Toggle { text: "Панель задач (в сеансе Tessera)"; checked: Theme.taskbar; onToggled: (v) => Store.set("taskbar", v) }
            Toggle { text: "Прятать Пуск после запуска приложения"; checked: Store.settings.hideAfterLaunch !== false; onToggled: (v) => Store.set("hideAfterLaunch", v) }

            Heading { text: "Буфер обмена" }
            Toggle {
                text: "История буфера обмена (Super+V)"
                checked: Store.settings.clipboardHistory !== false
                onToggled: (v) => Store.set("clipboardHistory", v)
            }
            Button {
                visible: Store.settings.clipboardHistory !== false
                text: "Очистить историю"
                onClicked: Clipboard.clearAll()
            }
            Text {
                width: body.width
                wrapMode: Text.WordWrap
                topPadding: 6 * pane.uiScale
                text: "Пароли и секретные буферы не сохраняются. История живёт в памяти; на диск попадают только закреплённые записи."
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }

            readonly property bool showInputSettings: Toplevels.inTesseraSession || Shell.taskbarFlag
            Toggle {
                visible: parent.showInputSettings
                text: "Заголовки окон"
                checked: InputSettings.windowDecorations
                onToggled: (v) => InputSettings.setWindowDecorations(v)
            }
            Text {
                visible: parent.showInputSettings && !InputSettings.windowDecorations
                width: body.width
                wrapMode: Text.WordWrap
                text: "Окна без серверных заголовков (Metro) · Super+↑ развернуть, Alt+F4 закрыть"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }
            Text {
                visible: parent.showInputSettings
                text: "Анимации окон"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                topPadding: 8 * pane.uiScale; bottomPadding: 4 * pane.uiScale
            }
            Item {
                visible: parent.showInputSettings
                width: body.width
                height: animChoice.implicitHeight
                enabled: InputSettings.activeCompositor === "wayfire"
                opacity: enabled ? 1.0 : 0.45
                Choice {
                    id: animChoice
                    options: [
                        { id: "normal", name: "Обычные" },
                        { id: "simple", name: "Упрощённые" },
                        { id: "off", name: "Выкл." }
                    ]
                    value: InputSettings.windowAnimations
                    onPicked: (id) => InputSettings.setWindowAnimations(id)
                }
            }
            Text {
                visible: parent.showInputSettings && (InputSettings.activeCompositor !== "wayfire" || InputSettings.windowAnimations === "simple")
                width: body.width
                wrapMode: Text.WordWrap
                text: InputSettings.activeCompositor !== "wayfire"
                    ? "В сеансе labwc анимации окон не поддерживаются — переключите композитор на Wayfire"
                    : "Только плавное проявление и затухание (fade, 120 мс)"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
                topPadding: 4 * pane.uiScale
            }
            Text {
                visible: parent.showInputSettings
                text: "Композитор сеанса"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                topPadding: 10 * pane.uiScale; bottomPadding: 4 * pane.uiScale
            }
            Choice {
                visible: parent.showInputSettings
                options: [
                    { id: "wayfire", name: "Wayfire" },
                    { id: "labwc", name: "labwc (слабые ПК)" }
                ]
                value: InputSettings.preferredCompositor
                onPicked: (id) => InputSettings.setPreferredCompositor(id)
            }
            Text {
                visible: parent.showInputSettings
                width: body.width
                wrapMode: Text.WordWrap
                text: "Применится после повторного входа в сеанс (сейчас: " + InputSettings.activeCompositor + ")"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
                topPadding: 4 * pane.uiScale
            }
            Toggle {
                visible: parent.showInputSettings
                text: "Применять цвета к приложениям"
                checked: Theme.appThemeSync
                onToggled: (v) => Store.set("appThemeSync", v)
            }
            Text {
                visible: parent.showInputSettings
                width: body.width
                wrapMode: Text.WordWrap
                text: "Тёмная тема, акцент и плоские углы для GTK-приложений. Внимание: эти настройки общие с GNOME — после возвращения в GNOME тема и шрифт останутся изменёнными"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }
            Heading { visible: parent.showInputSettings; text: "Клавиатура и мышь" }
            Text {
                visible: parent.showInputSettings
                text: "Раскладки: " + InputSettings.layouts.join(", ").toUpperCase()
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; bottomPadding: 6 * pane.uiScale
            }
            Flow {
                visible: parent.showInputSettings
                width: body.width
                spacing: 6 * pane.uiScale
                Repeater {
                    model: [
                        { id: "us", name: "EN (us)" },
                        { id: "ru", name: "RU (ru)" },
                        { id: "de", name: "DE (de)" },
                        { id: "fr", name: "FR (fr)" },
                        { id: "ua", name: "UK (ua)" },
                        { id: "es", name: "ES (es)" }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool on: InputSettings.layouts.indexOf(modelData.id) >= 0
                        width: (body.width - 12 * pane.uiScale) / 3
                        height: 36 * pane.uiScale
                        color: on ? Theme.accent : "transparent"
                        border.width: on ? 0 : 1
                        border.color: Theme.faint
                        Text {
                            anchors.centerIn: parent
                            text: modelData.name
                            color: Theme.fg
                            font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                        }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: InputSettings.toggleLayout(modelData.id)
                        }
                    }
                }
            }
            Text {
                visible: parent.showInputSettings
                text: "Переключение раскладки"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                topPadding: 10 * pane.uiScale; bottomPadding: 4 * pane.uiScale
            }
            Choice {
                visible: parent.showInputSettings
                options: [
                    { id: "alt_shift", name: "Alt+Shift" },
                    { id: "win_space", name: "Super+Space" },
                    { id: "alt_shift+win_space", name: "Alt+Shift + Super+Space" },
                    { id: "ctrl_shift", name: "Ctrl+Shift" }
                ]
                value: InputSettings.toggleShortcut
                onPicked: (id) => InputSettings.setToggleShortcut(id)
            }
            Text {
                visible: parent.showInputSettings
                text: "Задержка повтора клавиш · " + InputSettings.repeatDelay + " мс"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; topPadding: 10 * pane.uiScale
            }
            Slider {
                visible: parent.showInputSettings
                value: Math.max(0, Math.min(1, (InputSettings.repeatDelay - 150) / 850))
                onMoved: (v) => InputSettings.setRepeatDelay(Math.round(150 + v * 850))
                Accessible.name: "Задержка повтора клавиш"
            }
            Text {
                visible: parent.showInputSettings
                text: "Скорость повтора клавиш · " + InputSettings.repeatRate + " симв/с"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; topPadding: 4 * pane.uiScale
            }
            Slider {
                visible: parent.showInputSettings
                value: Math.max(0, Math.min(1, (InputSettings.repeatRate - 10) / 50))
                onMoved: (v) => InputSettings.setRepeatRate(Math.round(10 + v * 50))
                Accessible.name: "Скорость повтора клавиш"
            }
            Text {
                visible: parent.showInputSettings && InputSettings.activeCompositor === "wayfire"
                text: "Устройство указателя"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                topPadding: 8 * pane.uiScale; bottomPadding: 4 * pane.uiScale
            }
            Choice {
                visible: parent.showInputSettings && InputSettings.activeCompositor === "wayfire"
                options: [
                    { id: "touchpad", name: "Тачпад" },
                    { id: "mouse", name: "Мышь" }
                ]
                value: InputSettings.pointerDevice
                onPicked: (id) => InputSettings.setPointerDevice(id)
            }
            Text {
                visible: parent.showInputSettings
                text: (InputSettings.activeCompositor === "wayfire"
                       ? "Скорость " + (InputSettings.pointerDevice === "mouse" ? "мыши" : "тачпада")
                       : "Скорость мыши и тачпада")
                      + " · " + (InputSettings.pointerSpeed >= 0 ? "+" : "") + InputSettings.pointerSpeed.toFixed(2)
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale; topPadding: 6 * pane.uiScale
            }
            Slider {
                visible: parent.showInputSettings
                value: Math.max(0, Math.min(1, (InputSettings.pointerSpeed + 1.0) / 2.0))
                onMoved: (v) => InputSettings.setPointerSpeed(v * 2.0 - 1.0)
                Accessible.name: "Скорость указателя"
            }
            Toggle {
                visible: parent.showInputSettings
                text: InputSettings.activeCompositor === "wayfire"
                      ? "Естественная прокрутка (" + (InputSettings.pointerDevice === "mouse" ? "мышь" : "тачпад") + ")"
                      : "Естественная прокрутка"
                checked: InputSettings.naturalScroll
                onToggled: (v) => InputSettings.setNaturalScroll(v)
            }
            Toggle {
                visible: parent.showInputSettings
                text: "Касание тачпада = клик"
                checked: InputSettings.tapToClick
                onToggled: (v) => InputSettings.setTapToClick(v)
            }
            Text {
                visible: parent.showInputSettings && InputSettings.availableCursorThemes.length > 0
                text: "Тема курсора" + (InputSettings.cursorTheme ? " · " + InputSettings.cursorTheme : "")
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                topPadding: 10 * pane.uiScale; bottomPadding: 6 * pane.uiScale
            }
            Flow {
                visible: parent.showInputSettings && InputSettings.availableCursorThemes.length > 0
                width: body.width
                spacing: 6 * pane.uiScale
                Repeater {
                    model: InputSettings.availableCursorThemes
                    delegate: Rectangle {
                        required property string modelData
                        readonly property bool on: InputSettings.cursorTheme === modelData
                        width: (body.width - 6 * pane.uiScale) / 2
                        height: 34 * pane.uiScale
                        color: on ? Theme.accent : "transparent"
                        border.width: on ? 0 : 1
                        border.color: Theme.faint
                        Text {
                            anchors.centerIn: parent
                            width: parent.width - 12 * pane.uiScale
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData
                            color: Theme.fg
                            font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
                            elide: Text.ElideRight
                        }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: InputSettings.setCursorTheme(modelData)
                        }
                    }
                }
            }
            Text {
                visible: parent.showInputSettings
                text: "Размер курсора"
                color: Theme.dim; font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                topPadding: 10 * pane.uiScale; bottomPadding: 4 * pane.uiScale
            }
            Choice {
                visible: parent.showInputSettings
                options: [
                    { id: "16", name: "16 px" },
                    { id: "24", name: "24 px" },
                    { id: "32", name: "32 px" },
                    { id: "48", name: "48 px" }
                ]
                value: String(InputSettings.cursorSize)
                onPicked: (id) => InputSettings.setCursorSize(Number(id))
            }

            Heading { text: "Клавиша Super" }
            Text {
                width: body.width
                wrapMode: Text.WordWrap
                text: "Назначьте команду «tessera-shell» на клавишу Super или Super+S в настройках клавиатуры вашего окружения. Повторное нажатие прячет Пуск."
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 13 * pane.uiScale
                lineHeight: 1.15
            }

            Heading { text: "Начальный экран" }
            Rectangle {
                width: resetText.implicitWidth + 32 * pane.uiScale
                height: 38 * pane.uiScale
                color: rm.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                border.width: 2 * pane.uiScale
                border.color: pane.confirmReset ? "#FF6B6B" : Theme.fg
                Text {
                    id: resetText
                    anchors.centerIn: parent
                    text: pane.confirmReset ? "Точно сбросить раскладку?" : "Вернуть плитки по умолчанию"
                    color: Theme.fg
                    font.family: Theme.font; font.pixelSize: 14 * pane.uiScale
                }
                MouseArea {
                    id: rm
                    anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: { if (pane.confirmReset) { pane.confirmReset = false; pane.reset() } else pane.confirmReset = true }
                }
            }

            Text {
                topPadding: 30 * pane.uiScale
                width: body.width
                wrapMode: Text.WordWrap
                text: "Tessera " + Shell.version + "\nРаскладка: " + Store.path
                color: Qt.rgba(1, 1, 1, 0.4)
                font.family: Theme.font; font.pixelSize: 12 * pane.uiScale
            }
        }
    }
    onVisibleChanged: if (!visible) confirmReset = false
}
