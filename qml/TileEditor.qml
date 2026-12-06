import QtQuick
import QtQuick.Dialogs
import Tessera
import Tessera.Core
import "controls"

// Боковая панель «Плитка»: общие свойства любой плитки и настройки своей.
// Правки применяются сразу через fieldChanged → commit() в Main.qml.
Rectangle {
    id: pane
    property real uiScale: 1
    property bool open: false
    property string tileKey: ""
    property var tile: ({})

    // Локальные значения полей. Не перечитываем их из tile на каждый commit,
    // иначе курсор в поле ввода прыгал бы на каждый набранный символ.
    property string title: ""
    property string action: "url"
    property string target: ""
    property bool terminal: false
    property string tint: ""
    property string icon: ""
    property string image: ""

    readonly property bool custom: tile.type === "custom"
    readonly property bool showTitle: custom || tile.type === "app"
    readonly property bool showIcon: custom || tile.type === "app"

    signal close()
    signal fieldChanged(string key, string field, var value)

    function load(t, key) {
        tileKey = key
        tile = t || ({})
        title = t.title || ""
        action = t.action || "url"
        target = t.target || ""
        terminal = t.terminal === true
        tint = t.color || ""
        icon = t.icon || ""
        image = t.image || ""
        titleBox.text = title
        targetBox.text = target
    }
    function push(field, value) {
        if (tileKey !== "") fieldChanged(tileKey, field, value)
    }

    width: Math.min(parent.width, 440 * uiScale)
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    x: open ? parent.width - width : parent.width
    visible: x < parent.width
    z: 700
    color: Theme.surface
    focus: open
    Behavior on x { NumberAnimation { duration: 380; easing.type: Theme.easeOut } }
    onOpenChanged: if (open) forceActiveFocus()
    Keys.onEscapePressed: (e) => { if (pane.open) { pane.close(); e.accepted = true } }

    MouseArea { anchors.fill: parent }
    // Внутренний край панели — полоса акцента, как у «Персонализации».
    Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: Theme.edgeLine; color: Theme.accent; z: 100 }

    FileDialog {
        id: pickPathFile
        title: "Файл для плитки"
        fileMode: FileDialog.OpenFile
        onAccepted: { pane.target = selectedFile.toLocalFile(); targetBox.text = pane.target; pane.push("target", pane.target) }
    }
    FolderDialog {
        id: pickPathFolder
        title: "Папка для плитки"
        onAccepted: { pane.target = selectedFolder.toLocalFile(); targetBox.text = pane.target; pane.push("target", pane.target) }
    }
    FileDialog {
        id: pickIcon
        title: "Значок для плитки"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.svg *.webp *.bmp *.xpm)"]
        onAccepted: { pane.icon = selectedFile.toString(); pane.push("icon", pane.icon) }
    }
    FileDialog {
        id: pickImage
        title: "Картинка для плитки"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: { pane.image = selectedFile.toString(); pane.push("image", pane.image) }
    }

    // ---------- шапка ----------
    Rectangle {
        id: head
        width: parent.width
        height: Math.round(56 * pane.uiScale)
        color: Theme.surface
        GlyphButton {
            x: Math.round(12 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            uiScale: pane.uiScale
            glyph: "‹"
            accessibleName: "Закрыть"
            onClicked: pane.close()
        }
        Text {
            x: Math.round(58 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            text: "Плитка"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Light
            font.pixelSize: Math.round(20 * pane.uiScale)
        }
        MetroButton {
            anchors.right: parent.right
            anchors.rightMargin: Math.round(16 * pane.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            uiScale: pane.uiScale
            text: "Готово"
            onClicked: pane.close()
        }
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: 1
            color: Theme.line
        }
    }

    Flickable {
        id: scroller
        anchors.top: head.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentHeight: body.height + Math.round(32 * pane.uiScale)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            x: Math.round(16 * pane.uiScale)
            width: parent.width - Math.round(32 * pane.uiScale)
            topPadding: Math.round(4 * pane.uiScale)
            spacing: 0

            Heading { uiScale: pane.uiScale; text: "Свойства" }
            SettingsCard {
                uiScale: pane.uiScale
                SettingRow {
                    uiScale: pane.uiScale
                    visible: pane.showTitle
                    title: "Название"
                    description: "Подпись на плитке"
                    TextBox {
                        id: titleBox
                        uiScale: pane.uiScale
                        width: 200 * pane.uiScale
                        placeholderText: "Название плитки"
                        onTextEdited: (text) => { pane.title = text; pane.push("title", text) }
                    }
                }
                // Тип действия: раскрываем на всю ширину карточки.
                Item {
                    visible: pane.custom
                    width: parent.width
                    height: pane.custom ? actionCol.height + 28 * pane.uiScale : 0
                    Column {
                        id: actionCol
                        x: 20 * pane.uiScale
                        y: 14 * pane.uiScale
                        width: parent.width - 40 * pane.uiScale
                        spacing: 8 * pane.uiScale
                        Text {
                            text: "Тип действия"
                            color: Theme.fg
                            font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 15 * pane.uiScale
                        }
                        Choice {
                            uiScale: pane.uiScale
                            width: parent.width
                            options: [
                                { id: "url", name: "Ссылка" },
                                { id: "path", name: "Файл или папка" },
                                { id: "command", name: "Команда" }
                            ]
                            value: pane.action
                            onPicked: (id) => { pane.action = id; pane.push("action", id) }
                        }
                    }
                }
                Item {
                    visible: pane.custom
                    width: parent.width
                    height: pane.custom ? targetCol.height + 28 * pane.uiScale : 0
                    Column {
                        id: targetCol
                        x: 20 * pane.uiScale
                        y: 14 * pane.uiScale
                        width: parent.width - 40 * pane.uiScale
                        spacing: 8 * pane.uiScale
                        Text {
                            text: pane.action === "path" ? "Путь" : pane.action === "command" ? "Команда" : "Адрес"
                            color: Theme.fg
                            font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 15 * pane.uiScale
                        }
                        Row {
                            width: parent.width
                            spacing: 8 * pane.uiScale
                            TextBox {
                                id: targetBox
                                uiScale: pane.uiScale
                                width: parent.width - (browse.width + browseFolder.width + 16 * pane.uiScale) * (pane.action === "path" ? 1 : 0)
                                placeholderText: pane.action === "command" ? "например, btop"
                                                 : pane.action === "path" ? "/home/user/Документы"
                                                 : "https://example.org"
                                onTextEdited: (text) => { pane.target = text; pane.push("target", text) }
                            }
                            MetroButton {
                                id: browse
                                visible: pane.action === "path"
                                uiScale: pane.uiScale
                                text: "Обзор…"
                                onClicked: pickPathFile.open()
                            }
                            MetroButton {
                                id: browseFolder
                                visible: pane.action === "path"
                                uiScale: pane.uiScale
                                text: "Папка…"
                                onClicked: pickPathFolder.open()
                            }
                        }
                    }
                }
                SettingRow {
                    uiScale: pane.uiScale
                    visible: pane.custom && pane.action === "command"
                    title: "В терминале"
                    description: "Открыть команду в окне терминала"
                    Toggle {
                        uiScale: pane.uiScale
                        checked: pane.terminal
                        onToggled: (v) => { pane.terminal = v; pane.push("terminal", v) }
                    }
                }
            }

            Heading { uiScale: pane.uiScale; text: "Цвет" }
            SettingsCard {
                uiScale: pane.uiScale
                Item {
                    width: parent.width
                    height: colorCol.height + Math.round(32 * pane.uiScale)
                    Column {
                        id: colorCol
                        x: 16 * pane.uiScale
                        y: 16 * pane.uiScale
                        width: parent.width - 32 * pane.uiScale
                        spacing: 10 * pane.uiScale
                        Grid {
                            width: parent.width
                            columns: 8
                            spacing: 8 * pane.uiScale
                            Repeater {
                                model: Theme.accents
                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool on: pane.tint !== "" && Qt.colorEqual(pane.tint, modelData.c)
                                    width: (colorCol.width - 7 * 8 * pane.uiScale) / 8
                                    height: width
                                    color: modelData.c
                                    border.width: on ? 3 * pane.uiScale : 1
                                    border.color: on ? Theme.fg : Theme.line
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: { pane.tint = modelData.c; pane.push("color", modelData.c) }
                                    }
                                    Accessible.role: Accessible.Button
                                    Accessible.name: modelData.name
                                    Accessible.checked: on
                                }
                            }
                        }
                        Row {
                            spacing: 10 * pane.uiScale
                            MetroButton {
                                uiScale: pane.uiScale
                                text: "Как в теме"
                                onClicked: { pane.tint = ""; pane.push("color", "") }
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: pane.tint === "" ? "Цвет темы" : pane.tint
                                color: Theme.dim
                                font.family: Theme.font; font.pixelSize: 14 * pane.uiScale
                            }
                        }
                    }
                }
            }

            Heading { uiScale: pane.uiScale; text: "Значок и картинка" }
            SettingsCard {
                uiScale: pane.uiScale
                Item {
                    visible: pane.showIcon
                    width: parent.width
                    height: pane.showIcon ? iconCol.height + 28 * pane.uiScale : 0
                    Column {
                        id: iconCol
                        x: 20 * pane.uiScale
                        y: 14 * pane.uiScale
                        width: parent.width - 40 * pane.uiScale
                        spacing: 8 * pane.uiScale
                        Text {
                            text: "Значок"
                            color: Theme.fg
                            font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 15 * pane.uiScale
                        }
                        Row {
                            width: parent.width
                            spacing: 8 * pane.uiScale
                            Dropdown {
                                uiScale: pane.uiScale
                                width: parent.width - (resetIcon.width + 8 * pane.uiScale) * (pane.tile.type === "app" ? 1 : 0)
                                options: pane.iconOptions
                                value: pane.icon
                                onPicked: (id) => {
                                    if (id === "__file__") { pickIcon.open(); return }
                                    pane.icon = id
                                    pane.push("icon", id)
                                }
                            }
                            MetroButton {
                                id: resetIcon
                                visible: pane.tile.type === "app"
                                uiScale: pane.uiScale
                                text: "Сброс"
                                onClicked: { pane.icon = ""; pane.push("icon", "") }
                            }
                        }
                    }
                }
                SettingRow {
                    uiScale: pane.uiScale
                    title: "Картинка"
                    description: "Фон плитки на весь размер"
                    Row {
                        spacing: 8 * pane.uiScale
                        Rectangle {
                            visible: pane.image !== ""
                            width: 64 * pane.uiScale
                            height: 36 * pane.uiScale
                            color: Theme.well
                            clip: true
                            Image {
                                anchors.fill: parent
                                source: pane.image
                                sourceSize: Qt.size(128, 72)
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                        }
                        MetroButton {
                            uiScale: pane.uiScale
                            text: "Выбрать…"
                            onClicked: pickImage.open()
                        }
                        MetroButton {
                            visible: pane.image !== ""
                            uiScale: pane.uiScale
                            text: "Убрать"
                            onClicked: { pane.image = ""; pane.push("image", "") }
                        }
                    }
                }
            }
        }
    }

    readonly property var iconOptions: {
        const out = [{ id: "", name: pane.tile.type === "app" ? "Как у приложения" : "По умолчанию" }]
        const common = [
            { id: "application-x-executable", name: "Приложение" },
            { id: "web-browser", name: "Браузер" },
            { id: "internet-web-browser", name: "Интернет" },
            { id: "folder", name: "Папка" },
            { id: "folder-download", name: "Загрузки" },
            { id: "system-file-manager", name: "Файлы" },
            { id: "utilities-terminal", name: "Терминал" },
            { id: "text-editor", name: "Редактор" },
            { id: "multimedia-player", name: "Медиаплеер" },
            { id: "audio-x-generic", name: "Музыка" },
            { id: "image-x-generic", name: "Изображение" },
            { id: "video-x-generic", name: "Видео" },
            { id: "preferences-system", name: "Настройки" },
            { id: "mail-message", name: "Почта" },
            { id: "camera-photo", name: "Камера" },
            { id: "applications-games", name: "Игры" }
        ]
        for (let i = 0; i < common.length; ++i) out.push(common[i])
        if (pane.icon !== "" && !out.some(o => o.id === pane.icon))
            out.push({ id: pane.icon, name: pane.icon.indexOf("file:") === 0 ? "Свой файл" : pane.icon })
        out.push({ id: "__file__", name: "Свой файл…" })
        return out
    }
}
