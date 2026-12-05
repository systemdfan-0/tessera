import QtQuick
import QtQuick.Effects

// Стеклянная плитка: размытый слой обоев (через один общий Backdrop на экран),
// лёгкий цветовой тинт, преломление на кромке 6–10px и блик, следящий за курсором.
Item {
    id: root

    // Один общий источник размытых обоев на весь экран (в Main.qml создаётся один раз).
    // Идея: один MultiEffect + один ShaderEffectSource обслуживают все плитки сразу.
    component Backdrop: Item {
        id: bd
        // Исходный элемент обоев (например, Item с Wallpaper + Backdrop)
        property Item source: null
        property bool active: true
        // Параметры размытия MultiEffect
        property real blur: 0.72
        property int blurMax: 48
        property real blurMultiplier: 1.0
        property real saturation: 0.12
        // Масштаб текстуры (0.5 снижает нагрузку на GPU в 4 раза и делает blur мягче)
        property real textureScale: 0.5

        readonly property bool isGlassBackdrop: true
        readonly property alias texture: blurredSource
        readonly property size logicalSize: Qt.size(
            width > 0 ? width : (source ? source.width : 0),
            height > 0 ? height : (source ? source.height : 0)
        )

        visible: active && source !== null
        // Не перехватывает клики; сам эффект прячется через hideSource у blurredSource
        enabled: false

        ShaderEffectSource {
            id: rawWallpaper
            anchors.fill: parent
            sourceItem: bd.active ? bd.source : null
            live: bd.active
            hideSource: false
            visible: false
            smooth: true
            textureSize: Qt.size(
                Math.max(2, Math.round(bd.logicalSize.width * bd.textureScale)),
                Math.max(2, Math.round(bd.logicalSize.height * bd.textureScale))
            )
        }

        MultiEffect {
            id: fx
            anchors.fill: parent
            source: bd.active && bd.source ? rawWallpaper : null
            blurEnabled: true
            blur: bd.blur
            blurMax: bd.blurMax
            blurMultiplier: bd.blurMultiplier
            saturation: bd.saturation
            autoPaddingEnabled: false
            visible: bd.active && bd.source !== null
        }

        ShaderEffectSource {
            id: blurredSource
            sourceItem: bd.active && bd.source ? fx : null
            live: bd.active
            hideSource: true
            visible: false
            smooth: true
            textureSize: rawWallpaper.textureSize
        }
    }

    // Принимает GlassTile.Backdrop (рекомендуется), готовый ShaderEffectSource/Image
    // или обычный Item (тогда включится локальный запасной Backdrop).
    property var source: null

    // Прямоугольник этой плитки в координатах обоев (если не задан — берётся x/y/width/height).
    property rect tileRect: Qt.rect(0, 0, 0, 0)

    // Полный размер обоев; выводится автоматически из source, если не указан явно.
    property size sourceSize: Qt.size(0, 0)

    // Цвет плитки (обычно Theme.tileColor(tile)) и плотность тинта (~0.35).
    property color tint: "#1BA1E2"
    property real tintAlpha: 0.35

    // Позиция курсора (в координатах обоев/окна; при pointerLocal: true — локально в плитке).
    property point pointer: Qt.point(-10000, -10000)
    property bool pointerLocal: false

    // Масштаб интерфейса и параметры оптики стекла.
    property real uiScale: 1.0
    property real bevelWidth: 8 * uiScale
    property real refraction: 10 * uiScale
    property real dispersion: 0.25
    property real highlight: 1.0
    property real cornerRadius: 0

    // Для сырого ShaderEffectSource/Image можно задать blur > 0, если он не размыт заранее.
    property bool sourceBlurred: false
    property real blur: 0.72
    property int blurMax: 48

    property url shaderUrl: "qrc:/qt/qml/Tessera/shaders/glass.frag.qsb"

    // --- внутренние вычисления ---
    readonly property bool _isBackdrop: source !== null && source !== undefined && source.isGlassBackdrop === true
    readonly property bool _isTextureProvider: !_isBackdrop && source !== null && source !== undefined && (
        source.sourceItem !== undefined ||
        source.fillMode !== undefined ||
        (source.layer !== undefined && source.layer.enabled === true)
    )
    readonly property bool _needsLocalBackdrop: !_isBackdrop && !_isTextureProvider && source !== null && source !== undefined

    readonly property rect _effectiveRect: (tileRect.width > 0 && tileRect.height > 0)
        ? tileRect
        : Qt.rect(x, y, width, height)

    readonly property size _effectiveSourceSize: {
        if (sourceSize.width > 0 && sourceSize.height > 0) return sourceSize
        if (_isBackdrop && source.logicalSize.width > 0 && source.logicalSize.height > 0) return source.logicalSize
        if (source && source.width > 0 && source.height > 0) return Qt.size(source.width, source.height)
        return Qt.size(Math.max(1, _effectiveRect.width), Math.max(1, _effectiveRect.height))
    }

    readonly property var _effectiveTexture: {
        if (_isBackdrop) return source.texture
        if (_isTextureProvider) return source
        if (_needsLocalBackdrop && localBackdropLoader.item) return localBackdropLoader.item.texture
        return null
    }

    readonly property bool _canUseShader: GraphicsInfo.api !== GraphicsInfo.Software && _effectiveTexture !== null

    Loader {
        id: localBackdropLoader
        active: root._needsLocalBackdrop && root.GraphicsInfo.api !== GraphicsInfo.Software
        anchors.fill: parent
        sourceComponent: Backdrop {
            source: root.source
            blur: root.blur
            blurMax: root.blurMax
            width: root._effectiveSourceSize.width
            height: root._effectiveSourceSize.height
        }
    }

    Loader {
        id: shaderLoader
        anchors.fill: parent
        active: root._canUseShader
        sourceComponent: ShaderEffect {
            anchors.fill: parent
            blending: true
            supportsAtlasTextures: false

            property var source: root._effectiveTexture
            property size tileSize: Qt.size(Math.max(1, width), Math.max(1, height))
            property size sourceSize: root._effectiveSourceSize
            property vector4d tileRect: Qt.vector4d(
                root._effectiveRect.x,
                root._effectiveRect.y,
                root._effectiveRect.width,
                root._effectiveRect.height
            )
            property point pointer: root.pointerLocal
                ? root.pointer
                : Qt.point(root.pointer.x - root._effectiveRect.x, root.pointer.y - root._effectiveRect.y)
            property real bevelWidth: root.bevelWidth
            property real refraction: root.refraction
            property real dispersion: root.dispersion
            property real tintAlpha: root.tintAlpha
            property real highlight: root.highlight
            property real frostBlur: (root._isBackdrop || root._needsLocalBackdrop || root.sourceBlurred) ? 0.0 : root.blur
            property real cornerRadius: root.cornerRadius
            property color tint: root.tint

            fragmentShader: root.shaderUrl
        }
    }

    // Запасной вариант без шейдеров (Software renderer или пустой source)
    Rectangle {
        anchors.fill: parent
        visible: !root._canUseShader
        radius: root.cornerRadius
        color: Qt.rgba(root.tint.r, root.tint.g, root.tint.b, Math.min(1.0, root.tintAlpha + 0.22))
        border.width: Math.max(1, root.uiScale)
        border.color: Qt.rgba(1, 1, 1, 0.26)
        antialiasing: root.cornerRadius > 0
    }
}
