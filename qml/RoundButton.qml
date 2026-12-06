import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Круглая кнопка в духе Windows 8: тонкий круг и знак внутри
Item {
    id: b
    property real size: 38
    property string glyph: ""
    property string label: ""
    property string accessibleName: label
    property bool dark: false
    signal clicked()
    width: Math.max(size, lbl.implicitWidth)
    height: size + (label ? lbl.implicitHeight + 6 : 0)

    Rectangle {
        id: circle
        anchors.horizontalCenter: parent.horizontalCenter
        width: b.size; height: b.size; radius: b.size / 2
        color: ma.pressed ? Theme.fg : (ma.containsMouse ? Qt.rgba(1, 1, 1, 0.16) : "transparent")
        border.width: Math.max(1.5, b.size / 22)
        border.color: Theme.fg
        Behavior on color { ColorAnimation { duration: 90 } }
        Shape {
            anchors.centerIn: parent
            width: 24; height: 24
            scale: b.size / 40
            ShapePath {
                strokeColor: ma.pressed ? "#000000" : Theme.fg
                strokeWidth: 1.8
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: b.glyph }
            }
        }
    }
    Text {
        id: lbl
        visible: b.label !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: circle.bottom
        anchors.topMargin: 6
        text: b.label
        color: Theme.fg
        font.family: Theme.font
        font.pixelSize: 14 * b.size / 40
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: b.clicked()
    }
    Accessible.role: Accessible.Button
    Accessible.name: b.accessibleName
}
