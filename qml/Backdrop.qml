import QtQuick
import QtQuick.Shapes
import Tessera
import Tessera.Core

// Узор фона, который едет медленнее плиток (параллакс, как на Пуске Windows 8)
Item {
    id: bd
    property real offset: 0
    clip: true
    Shape {
        x: -bd.offset * 0.22 - bd.height * 0.2
        y: 0
        width: bd.width * 3
        height: bd.height
        opacity: 0.09
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: Theme.fg
            strokeWidth: 1.2
            fillColor: "transparent"
            // мозаика из ромбов разного размера — «тессеры»
            PathSvg {
                path: {
                    let p = ""
                    const H = bd.height, step = H / 5
                    for (let i = 0; i < 26; i++) {
                        const cx = i * step * 0.9, cy = H * (0.25 + 0.5 * ((i * 37) % 11) / 11), r = step * (0.35 + ((i * 53) % 7) / 10)
                        p += "M" + (cx) + " " + (cy - r) + "L" + (cx + r) + " " + cy + "L" + cx + " " + (cy + r) + "L" + (cx - r) + " " + cy + "Z"
                    }
                    return p
                }
            }
        }
    }
}
