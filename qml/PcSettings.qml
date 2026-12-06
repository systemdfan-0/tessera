import QtQuick
import Tessera
import Tessera.Core

// «Параметры ПК» — полноэкранное приложение настроек в духе Windows 8 PC Settings:
// слева список категорий на тёмном фоне в цвет акцента, справа контент с крупными заголовками.
Rectangle {
    id: pc
    property real uiScale: 1
    property bool shown: false
    property string category: "personalization"
    property string reveal: ""   // раздел, к которому прокрутить (wallpaper | weather)
    signal close()
    signal resetLayout()

    readonly property var categories: [
        { id: "personalization", label: "Персонализация", hint: "Цвета, фон, обои и экран «Пуск»." },
        { id: "input", label: "Клавиатура и мышь", hint: "Раскладки, переключение языка, мышь и тачпад." },
        { id: "windows", label: "Окна и анимации", hint: "Рамки окон, анимации и поведение окон." },
        { id: "sound", label: "Звук", hint: "Устройства вывода и ввода, громкость приложений." },
        { id: "network", label: "Сеть", hint: "Wi-Fi и проводные подключения." },
        { id: "bluetooth", label: "Bluetooth", hint: "Наушники, мыши и другие устройства." },
        { id: "display", label: "Экран", hint: "Разрешение, частота и масштаб для каждого монитора." },
        { id: "power", label: "Питание", hint: "Батарея, сон и экономия энергии." },
        { id: "defaults", label: "Приложения по умолчанию", hint: "Чем открывать ссылки, почту, музыку и файлы." },
        { id: "about", label: "О системе", hint: "Компьютер и версия Tessera." }
    ]

    readonly property var current: {
        for (const c of categories) if (c.id === category) return c
        return categories[0]
    }
    readonly property string currentLabel: current.label

    function open(cat, revealSection) {
        category = cat || "personalization"
        reveal = revealSection || ""
        shown = true
    }
    function closePanel() { shown = false; reveal = ""; }

    readonly property color navBg: Theme.surface
    readonly property color contentBg: Theme.canvas

    visible: shown
    focus: shown
    anchors.fill: parent
    color: contentBg

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = true
            pc.close()
        }
    }

    // щелчок по контенту не проваливается под панель
    MouseArea { anchors.fill: parent }

    function pageSource() {
        switch (category) {
        case "input": return "pcsettings/InputPage.qml"
        case "windows": return "pcsettings/WindowsPage.qml"
        case "sound": return "pcsettings/SoundPage.qml"
        case "network": return "pcsettings/NetworkPage.qml"
        case "bluetooth": return "pcsettings/BluetoothPage.qml"
        case "display": return "pcsettings/DisplayPage.qml"
        case "power": return "pcsettings/PowerPage.qml"
        case "defaults": return "pcsettings/DefaultAppsPage.qml"
        case "about": return "pcsettings/AboutPage.qml"
        default: return "pcsettings/PersonalizationPage.qml"
        }
    }

    // Левая колонка с категориями
    Rectangle {
        id: nav
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Math.min(parent.width * 0.3, 320 * pc.uiScale)
        color: pc.navBg
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }

        Row {
            x: 24 * pc.uiScale
            y: 30 * pc.uiScale
            spacing: 18 * pc.uiScale
            RoundButton {
                size: 34 * pc.uiScale
                glyph: "M14 6l-6 6 6 6"
                accessibleName: "Назад"
                onClicked: pc.close()
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "Параметры ПК"
                color: Theme.fg
                font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 24 * pc.uiScale
            }
        }

        Column {
            id: navList
            anchors.top: parent.top
            anchors.topMargin: 110 * pc.uiScale
            anchors.left: parent.left
            anchors.right: parent.right
            Repeater {
                model: pc.categories
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool sel: pc.category === modelData.id
                    width: nav.width - 1
                    height: 46 * pc.uiScale
                    color: sel ? Theme.surfaceRaised : (mi.containsMouse ? Theme.surfaceHover : "transparent")
                    Rectangle {
                        visible: parent.sel
                        anchors.left: parent.left
                        width: 4 * pc.uiScale; height: parent.height
                        color: Theme.accent
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        x: 28 * pc.uiScale
                        width: parent.width - 40 * pc.uiScale
                        elide: Text.ElideRight
                        text: modelData.label
                        color: parent.sel ? Theme.fg : Theme.dim
                        font.family: Theme.font
                        font.weight: parent.sel ? Font.Medium : Font.Normal
                        font.pixelSize: 15 * pc.uiScale
                    }
                    MouseArea {
                        id: mi
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { pc.category = modelData.id; pc.reveal = "" }
                    }
                    Accessible.role: Accessible.ListItem
                    Accessible.name: modelData.label
                }
            }
        }
    }

    // Правая часть: заголовок и страница категории
    Item {
        anchors.left: nav.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        Text {
            id: pageTitle
            anchors.left: parent.left
            anchors.leftMargin: 48 * pc.uiScale
            anchors.top: parent.top
            anchors.topMargin: 36 * pc.uiScale
            text: pc.currentLabel
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 42 * pc.uiScale
        }
        Text {
            id: pageHint
            anchors.left: pageTitle.left
            anchors.top: pageTitle.bottom
            anchors.topMargin: 2 * pc.uiScale
            text: pc.current.hint || ""
            color: Theme.dim
            font.family: Theme.font; font.pixelSize: 15 * pc.uiScale
        }

        Loader {
            id: pageLoader
            anchors.top: pageHint.bottom
            anchors.topMargin: 10 * pc.uiScale
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            source: pc.pageSource()
            onLoaded: {
                if (!item) return
                item.uiScale = Qt.binding(function() { return pc.uiScale })
                if ("reveal" in item) item.reveal = Qt.binding(function() { return pc.reveal })
                if ("resetLayout" in item) item.resetLayout.connect(function() { pc.resetLayout() })
            }
        }
    }
}
