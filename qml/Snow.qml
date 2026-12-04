import QtQuick
import QtQuick.Particles

// Новогодний снег: несколько слоёв глубины, лёгкий параллакс за курсором.
// front: false — дальние слои (за плитками), true — ближний слой (поверх).
Item {
    id: snow
    property bool front: false
    property bool running: true
    property real uiScale: 1
    property point pointer: Qt.point(width / 2, height / 2)
    readonly property real px: width > 0 ? (pointer.x - width / 2) / width : 0
    readonly property real py: height > 0 ? (pointer.y - height / 2) / height : 0

    // depth 0..1: дальше — мельче, медленнее, слабее параллакс
    readonly property var layers: front
        ? [{ depth: 1.0, size: 15, rate: 3, speed: 120, max: 30, alpha: 0.5 }]
        : [{ depth: 0.15, size: 4, rate: 22, speed: 38, max: 320, alpha: 0.45 },
           { depth: 0.5, size: 7, rate: 9, speed: 70, max: 120, alpha: 0.7 }]

    ParticleSystem { id: sys; running: snow.running && snow.visible }

    Repeater {
        model: snow.layers
        delegate: Item {
            id: layer
            required property var modelData
            readonly property real d: modelData.depth
            // Поле шире экрана, чтобы при параллаксе не было пустых краёв
            x: -snow.width * 0.1 - snow.px * 80 * d * snow.uiScale
            y: -snow.py * 30 * d * snow.uiScale
            width: snow.width * 1.2
            height: snow.height
            Behavior on x { NumberAnimation { duration: 900; easing.type: Easing.OutCubic } }
            Behavior on y { NumberAnimation { duration: 900; easing.type: Easing.OutCubic } }

            ImageParticle {
                system: sys
                groups: ["l" + layer.modelData.depth]
                source: "qrc:///particleresources/fuzzydot.png"
                color: "#FFFFFF"
                alpha: layer.modelData.alpha
                alphaVariation: 0.25
                rotationVariation: 180
            }
            Emitter {
                id: em
                system: sys
                group: "l" + layer.modelData.depth
                y: -40 * snow.uiScale
                width: parent.width
                height: 1
                emitRate: layer.modelData.rate * Math.max(1, snow.width / 1600)
                maximumEmitted: layer.modelData.max
                lifeSpan: (snow.height + 120 * snow.uiScale) / (layer.modelData.speed * snow.uiScale) * 1000
                lifeSpanVariation: lifeSpan * 0.15
                startTime: lifeSpan // сразу полный экран снега, без «первой волны»
                size: layer.modelData.size * snow.uiScale
                sizeVariation: size * 0.4
                velocity: AngleDirection {
                    angle: 90; angleVariation: 12
                    magnitude: layer.modelData.speed * snow.uiScale
                    magnitudeVariation: magnitude * 0.3
                }
            }
            Wander {
                system: sys
                groups: ["l" + layer.modelData.depth]
                anchors.fill: parent
                xVariance: 40 * snow.uiScale * (0.4 + layer.modelData.depth)
                pace: 30 * snow.uiScale
            }
        }
    }
}
