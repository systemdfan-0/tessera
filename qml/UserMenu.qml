import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Справа вверху: имя, аватар и кнопка питания с меню
Item {
    id: um
    property real uiScale: 1
    property string menu: ""   // "", "user", "power"
    property string confirm: ""
    signal personalize()
    signal pcSettings()
    function act(id) {
        if (id === "personalize") { menu = ""; personalize() }
        else if (id === "pcsettings") { menu = ""; pcSettings() }
        else if (id === "quit") Shell.quit()
        else if (id === "suspend") { menu = ""; Launcher.power("suspend") }
        else if (id === "no") { confirm = ""; menu = "" }
        else if (id.startsWith("yes:")) { menu = ""; confirm = ""; Launcher.power(id.slice(4)) }
        else confirm = id   // выключение и перезагрузку переспрашиваем
    }
    width: rowItem.width
    height: 44 * uiScale

    Row {
        id: rowItem
        spacing: 14 * um.uiScale
        Item {
            width: userRow.width; height: 44 * um.uiScale
            Row {
                id: userRow
                spacing: 12 * um.uiScale
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: Sys.userName
                    color: Theme.fg
                    font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 22 * um.uiScale
                }
                Rectangle {
                    width: 40 * um.uiScale; height: width
                    color: Theme.accent
                    Text {
                        anchors.centerIn: parent
                        visible: !Sys.avatar
                        text: (Sys.userName || "?").charAt(0).toUpperCase()
                        color: Theme.fg
                        font.family: Theme.font; font.pixelSize: 20 * um.uiScale
                    }
                    Image { anchors.fill: parent; source: Sys.avatar; fillMode: Image.PreserveAspectCrop; visible: !!Sys.avatar }
                }
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: um.menu = um.menu === "user" ? "" : "user" }
        }
        RoundButton {
            anchors.verticalCenter: parent.verticalCenter
            size: 34 * um.uiScale
            glyph: "M12 4v7M7.5 7a7 7 0 1 0 9 0"
            accessibleName: "Питание"
            onClicked: { um.confirm = ""; um.menu = um.menu === "power" ? "" : "power" }
        }
    }

    // закрываем меню щелчком мимо
    MouseArea {
        parent: um.Window.contentItem
        anchors.fill: parent
        visible: um.menu !== ""
        z: 900
        onClicked: { um.menu = ""; um.confirm = "" }
    }

    Rectangle {
        parent: um.Window.contentItem
        z: 901
        visible: um.menu !== ""
        readonly property point at: um.mapToItem(um.Window.contentItem, um.width, um.height)
        x: at.x - width
        y: at.y + 8 * um.uiScale
        width: 250 * um.uiScale
        height: col.height + 12 * um.uiScale
        color: "#FFFFFF"
        Column {
            id: col
            y: 6 * um.uiScale
            width: parent.width
            Repeater {
                model: um.menu === "user"
                    ? [{ id: "personalize", text: "Персонализация" }, { id: "pcsettings", text: "Параметры ПК" }, { id: "quit", text: "Закрыть Tessera" }]
                    : um.confirm
                    ? [{ id: "yes:" + um.confirm, text: ({ poweroff: "Да, выключить", reboot: "Да, перезагрузить", logout: "Да, выйти из сеанса" })[um.confirm] }, { id: "no", text: "Отмена" }]
                    : [{ id: "suspend", text: "Спящий режим" }, { id: "poweroff", text: "Завершение работы" }, { id: "reboot", text: "Перезагрузка" }, { id: "logout", text: "Выйти из сеанса" }]
                delegate: Rectangle {
                    required property var modelData
                    width: col.width; height: 42 * um.uiScale
                    color: mi.containsMouse ? "#E6E6E6" : "transparent"
                    Text {
                        x: 18 * um.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text
                        color: modelData.id.startsWith("yes:") ? "#C50F1F" : "#000000"
                        font.family: Theme.font; font.pixelSize: 17 * um.uiScale
                    }
                    MouseArea {
                        id: mi
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: um.act(modelData.id)
                    }
                }
            }
        }
    }
}
