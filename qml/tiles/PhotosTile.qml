import QtQuick
import Tessera
import Tessera.Core

// Живая плитка «Фотографии»: медленный наезд камеры и смена снимков из папки «Изображения»
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    property var pics: Sys.pictures(40)
    property int idx: 0
    property bool front: true
    clip: true

    function next() {
        if (pics.length < 2) return
        idx = (idx + 1) % pics.length
        const target = front ? b : a
        target.source = pics[idx]
        front = !front
    }
    Timer { interval: 6500; running: t.live && t.pics.length > 1; repeat: true; onTriggered: t.next() }

    component Slide: Image {
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(Math.ceil(t.width * 1.3), Math.ceil(t.height * 1.3))
        asynchronous: true
        cache: false
        property bool shown: false
        opacity: shown && status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 1200; easing.type: Easing.InOutQuad } }
        transform: Scale {
            id: kb
            origin.x: t.width * 0.6; origin.y: t.height * 0.4
            xScale: 1; yScale: xScale
        }
        onShownChanged: if (shown && t.live) zoom.restart()
        NumberAnimation { id: zoom; target: kb; property: "xScale"; from: 1.0; to: 1.12; duration: 9000; easing.type: Easing.Linear }
    }
    Slide { id: a; source: t.pics.length ? t.pics[0] : ""; shown: t.front }
    Slide { id: b; shown: !t.front }

    Column {
        visible: t.pics.length === 0
        anchors.centerIn: parent
        spacing: 8 * t.uiScale
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 56 * t.uiScale; height: width
            sourceSize: Qt.size(96, 96)
            source: Theme.iconUrl("folder-pictures")
        }
        Text {
            width: t.width - 30 * t.uiScale
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: "Положите фото в папку «Изображения»"
            color: Theme.dim
            font.family: Theme.font; font.pixelSize: 15 * t.uiScale
        }
    }
    Rectangle {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 44 * t.uiScale
        gradient: Gradient { GradientStop { position: 0; color: "transparent" } GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.5) } }
    }
    Text {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        text: "Фотографии"
        color: Theme.fg
        font.family: Theme.font; font.pixelSize: 15 * t.uiScale
    }
}
