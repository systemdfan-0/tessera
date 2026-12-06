import QtQuick
import Tessera
import Tessera.Core

// Плоская кнопка. primary — залита акцентом (главное действие на экране),
// обычная — контурная. Одна и та же везде: настройки, панели, диалоги.
Rectangle {
    id: btn
    property real uiScale: 1
    property string text
    property bool primary: false
    signal clicked()
    implicitWidth: Math.max(96 * uiScale, btnText.implicitWidth + 36 * uiScale)
    width: implicitWidth
    height: 36 * btn.uiScale
    opacity: btn.enabled ? 1 : 0.4
    color: btn.primary
        ? (btnArea.pressed ? Qt.darker(Theme.accent, 1.2) : btnArea.containsMouse ? Qt.lighter(Theme.accent, 1.12) : Theme.accent)
        : (btnArea.pressed ? Theme.surfaceRaised : btnArea.containsMouse ? Theme.surfaceHover : "transparent")
    border.width: btn.primary ? 0 : 1
    border.color: Theme.lineStrong
    activeFocusOnTab: btn.enabled
    Keys.onReturnPressed: if (btn.enabled) btn.clicked()
    Keys.onEnterPressed: if (btn.enabled) btn.clicked()
    Keys.onSpacePressed: if (btn.enabled) btn.clicked()
    Text {
        id: btnText
        anchors.centerIn: parent
        text: btn.text
        color: Theme.fg
        font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 14 * btn.uiScale
    }
    Rectangle {
        visible: btn.activeFocus
        anchors.fill: parent; anchors.margins: -3 * btn.uiScale
        color: "transparent"; border.width: 1; border.color: Theme.fg
    }
    MouseArea { id: btnArea; anchors.fill: parent; enabled: btn.enabled; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    Accessible.role: Accessible.Button
    Accessible.name: btn.text
}
