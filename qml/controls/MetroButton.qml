import QtQuick
import Tessera
import Tessera.Core

// Плоская кнопка Metro с тонкой рамкой (общая для всех экранов настроек)
Rectangle {
    id: btn
    property real uiScale: 1
    property string text
    signal clicked()
    width: btnText.implicitWidth + 32 * btn.uiScale
    height: 38 * btn.uiScale
    opacity: btn.enabled ? 1 : 0.4
    color: btnArea.containsMouse && btn.enabled ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
    border.width: 2 * btn.uiScale
    border.color: btn.activeFocus ? Theme.accent : Theme.fg
    activeFocusOnTab: btn.enabled
    Keys.onReturnPressed: if (btn.enabled) btn.clicked()
    Keys.onEnterPressed: if (btn.enabled) btn.clicked()
    Keys.onSpacePressed: if (btn.enabled) btn.clicked()
    Text { id: btnText; anchors.centerIn: parent; text: btn.text; color: Theme.fg; font.family: Theme.font; font.pixelSize: 16 * btn.uiScale }
    MouseArea { id: btnArea; anchors.fill: parent; enabled: btn.enabled; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    Accessible.role: Accessible.Button
    Accessible.name: btn.text
}
