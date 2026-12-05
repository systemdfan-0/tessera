import QtQuick
import Tessera
import Tessera.Core

// Обои начального экрана: своя картинка, пиксель-арт или живой ASCII.
// Едут медленнее плиток — тот же параллакс, что у узора.
Item {
    id: wp
    property real offset: 0
    property point pointer: Qt.point(width / 2, height / 2)
    property bool running: true
    property real uiScale: 1
    property bool glowOn: true
    clip: true

    readonly property string mode: Theme.wallpaper
    readonly property string sourceUrl: {
        const kind = mode === "ascii" ? Theme.asciiSource : mode
        if (kind === "image" && Theme.wallpaperImage) return "file://" + Theme.wallpaperImage
        if (kind === "image" || kind === "pixel")
            return "image://pixelart/" + Theme.pixelScene + "/" + Theme.pixelSeed + "?accent=" + encodeURIComponent(Theme.accent)
        return ""
    }
    // Картинка шире экрана на 12% — запас для параллакса
    readonly property real slack: width * 0.12
    readonly property real shift: -Math.min(slack, offset * 0.05)

    Item {
        id: picture
        x: wp.shift
        width: wp.width + wp.slack
        height: wp.height
        visible: wp.mode !== "none" && wp.sourceUrl !== ""
        Image {
            anchors.fill: parent
            source: wp.mode === "none" ? "" : wp.sourceUrl
            fillMode: Image.PreserveAspectCrop
            sourceSize: wp.mode === "ascii" ? Qt.size(640, 360) : Qt.size(wp.width + wp.slack, wp.height)
            smooth: !wp.sourceUrl.startsWith("image://pixelart")
            asynchronous: true
            cache: false
        }
        // притемнение, чтобы плитки и подписи читались
        Rectangle { anchors.fill: parent; color: "#000000"; opacity: wp.mode === "ascii" ? 0 : 0.28 }
    }

    Loader {
        anchors.fill: parent
        active: wp.mode === "ascii" && wp.GraphicsInfo.api !== GraphicsInfo.Software
        sourceComponent: Item {
            // Атлас символов: одна строка, рисуется один раз
            readonly property string ramp: Theme.asciiStyle === "dense"
                ? " .'`^\",:;Il!i><~+_-?][}{1)(|/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$"
                : " .:-=+*#%@"
            readonly property real cw: Theme.asciiStyle === "dense" ? 7 : Theme.asciiStyle === "dots" ? 9 : 10
            Row {
                id: atlas
                visible: false
                Repeater {
                    model: parent.parent.ramp.length
                    delegate: Item {
                        required property int index
                        width: 24; height: 40
                        Text {
                            anchors.centerIn: parent
                            text: atlas.parent.ramp.charAt(index)
                            color: "#FFFFFF"
                            font.family: "monospace"; font.pixelSize: 34; font.bold: true
                        }
                    }
                }
            }
            ShaderEffectSource { id: glyphTex; sourceItem: atlas; hideSource: true; live: false; visible: false }
            ShaderEffectSource { id: srcTex; sourceItem: picture; hideSource: true; textureSize: Qt.size(480, 270); visible: false }

            ShaderEffect {
                id: fx
                anchors.fill: parent
                property var source: srcTex
                property var glyphs: glyphTex
                property size resolution: Qt.size(width, height)
                property size cell: Theme.asciiStyle === "dots" ? Qt.size(parent.cw * wp.uiScale, parent.cw * wp.uiScale)
                                                                 : Qt.size(parent.cw * wp.uiScale, parent.cw * 1.66 * wp.uiScale)
                property point mouse: wp.pointer
                property real time: 0
                property real mode: Theme.asciiStyle === "dots" ? 0 : 1
                property real glyphCount: parent.ramp.length
                property real glow: wp.glowOn ? 1 : 0
                Behavior on glow { NumberAnimation { duration: 600 } }
                property color tint: Theme.accent
                fragmentShader: "qrc:/qt/qml/Tessera/shaders/ascii.frag.qsb"
                NumberAnimation on time { from: 0; to: 6283; duration: 6283000; loops: Animation.Infinite; running: wp.running }
            }
        }
    }
}
