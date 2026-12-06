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
        { id: "personalization", label: "Персонализация" },
        { id: "input", label: "Клавиатура и мышь" },
        { id: "windows", label: "Окна и анимации" },
        { id: "sound", label: "Звук" },
        { id: "network", label: "Сеть" },
        { id: "bluetooth", label: "Bluetooth" },
        { id: "display", label: "Экран" },
        { id: "power", label: "Питание" },
        { id: "defaults", label: "Приложения по умолчанию" },
        { id: "about", label: "О системе" }
    ]

    readonly property string currentLabel: {
        for (const c of categories) if (c.id === category) return c.label
        return categories[0].label
    }

    function open(cat, revealSection) {
        category = cat || "personalization"
        reveal = revealSection || ""
        shown = true
    }
    function closePanel() { shown = false; reveal = ""; }

    readonly property color navBg: Qt.hsla(Theme.accent.hslHue, Math.min(0.7, Theme.accent.hslSaturation), 0.16, 1)
    readonly property color contentBg: Theme.surface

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
        width: Math.min(parent.width * 0.3, 340 * pc.uiScale)
        color: pc.navBg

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
                font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 26 * pc.uiScale
            }
        }

        Column {
            id: navList
            anchors.top: parent.top
            anchors.topMargin: 130 * pc.uiScale
            anchors.left: parent.left
            anchors.right: parent.right
            Repeater {
                model: pc.categories
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool sel: pc.category === modelData.id
                    width: nav.width
                    height: 54 * pc.uiScale
                    color: mi.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : (sel ? Qt.rgba(1, 1, 1, 0.10) : "transparent")
                    Rectangle {
                        visible: parent.sel
                        anchors.left: parent.left
                        width: 4 * pc.uiScale; height: parent.height
                        color: Theme.accent
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        x: 28 * pc.uiScale
                        text: modelData.label
                        color: parent.sel ? Theme.fg : Theme.dim
                        font.family: Theme.font
                        font.weight: parent.sel ? Font.DemiBold : Font.Normal
                        font.pixelSize: 18 * pc.uiScale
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
            anchors.topMargin: 44 * pc.uiScale
            text: pc.currentLabel
            color: Theme.fg
            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 40 * pc.uiScale
        }

        Loader {
            id: pageLoader
            anchors.top: pageTitle.bottom
            anchors.topMargin: 14 * pc.uiScale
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
