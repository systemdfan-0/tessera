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
    color: btnArea.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
    border.width: 2 * btn.uiScale
    border.color: Theme.fg
    Text { id: btnText; anchors.centerIn: parent; text: btn.text; color: Theme.fg; font.family: Theme.font; font.pixelSize: 14 * btn.uiScale }
    MouseArea { id: btnArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    Accessible.role: Accessible.Button
    Accessible.name: btn.text
}
