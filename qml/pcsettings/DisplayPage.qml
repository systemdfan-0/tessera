import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core
import "../controls"

// Экран: разрешение, частота обновления, масштаб и ориентация.
// После «Применить» параметры действуют 15 секунд и затем откатываются,
// если пользователь не нажал «Оставить».
Flickable {
    id: page
    property real uiScale: 1
    property string selectedName: ""
    property int chosenWidth: 0
    property int chosenHeight: 0
    property double chosenRefresh: 0
    property double chosenScale: 1
    property string chosenTransform: "normal"
    property bool wasPending: false
    property bool forceSync: false
    property bool resetting: false

    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + (Displays.pendingRevert ? 140 : 60) * uiScale

    readonly property var selected: {
        const list = Displays.outputs
        for (let i = 0; i < list.length; ++i)
            if (list[i].name === page.selectedName) return list[i]
        return list.length > 0 ? list[0] : null
    }

    readonly property var resolutions: {
        const output = page.selected
        if (!output || !output.modes) return []
        const list = []
        const byKey = ({})
        for (let i = 0; i < output.modes.length; ++i) {
            const mode = output.modes[i]
            const key = mode.width + "x" + mode.height
            if (byKey[key] === undefined) {
                const entry = { width: mode.width, height: mode.height, key: key,
                                preferred: !!mode.preferred }
                byKey[key] = entry
                list.push(entry)
            } else if (mode.preferred) {
                byKey[key].preferred = true
            }
        }
        return list
    }

    readonly property var refreshes: {
        const output = page.selected
        if (!output || !output.modes) return []
        const list = []
        for (let i = 0; i < output.modes.length; ++i) {
            const mode = output.modes[i]
            if (mode.width === page.chosenWidth && mode.height === page.chosenHeight)
                list.push(mode)
        }
        return list
    }

    readonly property bool dirty: {
        const output = page.selected
        if (!output || !output.current || output.current.width <= 0) return false
        return page.chosenWidth !== output.current.width
            || page.chosenHeight !== output.current.height
            || Math.abs(page.chosenRefresh - output.current.refresh) > 0.0005
            || Math.abs(page.chosenScale - output.scale) > 0.0005
            || page.chosenTransform !== output.transform
    }

    readonly property bool canApply: Displays.available && !Displays.busy
        && !Displays.pendingRevert && page.dirty && page.selected !== null
        && page.selected.current !== undefined && page.selected.current.width > 0

    function ensureSelection() {
        const list = Displays.outputs
        if (!list || list.length === 0) return
        for (let i = 0; i < list.length; ++i)
            if (list[i].name === page.selectedName) return
        page.selectedName = list[0].name
    }

    function resetFromCurrent() {
        const output = page.selected
        if (!output) {
            page.chosenWidth = 0
            page.chosenHeight = 0
            page.chosenRefresh = 0
            page.chosenScale = 1
            page.chosenTransform = "normal"
            return
        }

        const current = output.current
        if (current && current.width > 0) {
            page.chosenWidth = current.width
            page.chosenHeight = current.height
            page.chosenRefresh = current.refresh
        } else if (output.modes && output.modes.length > 0) {
            let mode = output.modes[0]
            for (let i = 0; i < output.modes.length; ++i) {
                if (output.modes[i].preferred) { mode = output.modes[i]; break }
            }
            page.chosenWidth = mode.width
            page.chosenHeight = mode.height
            page.chosenRefresh = mode.refresh
        } else {
            page.chosenWidth = 0
            page.chosenHeight = 0
            page.chosenRefresh = 0
        }

        page.chosenScale = output.scale > 0 ? output.scale : 1
        page.chosenTransform = output.transform ? output.transform : "normal"
    }

    function pickResolution(width, height) {
        page.chosenWidth = width
        page.chosenHeight = height
        if (!page.selected || !page.selected.modes) return

        let pick = null
        const current = page.selected.current
        for (let i = 0; i < page.selected.modes.length; ++i) {
            const mode = page.selected.modes[i]
            if (mode.width !== width || mode.height !== height) continue
            if (current && current.width === width && current.height === height
                && Math.abs(mode.refresh - current.refresh) < 0.0005) {
                pick = mode
                break
            }
            if (pick === null) pick = mode
            else if (mode.preferred && !pick.preferred) pick = mode
        }
        if (pick !== null) page.chosenRefresh = pick.refresh
    }

    function pickScale(scale) { page.chosenScale = scale }
    function pickTransform(transform) { page.chosenTransform = transform }

    function selectOutput(name) {
        if (Displays.pendingRevert) return
        page.selectedName = name
    }

    onSelectedChanged: {
        if (!Displays.pendingRevert)
            page.resetFromCurrent()
    }

    Component.onCompleted: {
        page.ensureSelection()
        if (Displays.outputs.length === 0 && !Displays.busy)
            Displays.refresh()
    }

    Connections {
        target: Displays
        function onChanged() {
            page.ensureSelection()

            if (Displays.pendingRevert && !page.wasPending) {
                page.wasPending = true
                confirmBar.forceActiveFocus()
            } else if (!Displays.pendingRevert && page.wasPending) {
                page.wasPending = false
                page.forceSync = true
            }

            if (page.forceSync && !Displays.busy) {
                page.forceSync = false
                page.resetFromCurrent()
            }
        }
    }

    readonly property bool ready: Displays.available && page.selected !== null

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Text {
            visible: !Displays.available
            width: body.width
            topPadding: 18 * page.uiScale
            wrapMode: Text.WordWrap
            text: Displays.busy ? "Читаю настройки экрана…"
                                : "Чтобы менять разрешение и частоту, установите пакет wlr-randr."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }

        // Мониторы — карточки; выбранная отмечена полосой акцента снизу.
        Flow {
            visible: Displays.available && Displays.outputs.length > 0
            width: body.width
            topPadding: 18 * page.uiScale
            spacing: 12 * page.uiScale
            Repeater {
                model: Displays.outputs
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    readonly property bool on: page.selected !== null && page.selected.name === modelData.name
                    width: 200 * page.uiScale
                    height: 108 * page.uiScale
                    color: om.containsMouse && !on ? Theme.surfaceHover : Theme.surfaceRaised
                    border.width: 1
                    border.color: on ? Theme.accent : Theme.line
                    opacity: Displays.pendingRevert && !on ? 0.4 : 1
                    Rectangle { visible: parent.on; anchors.bottom: parent.bottom; width: parent.width; height: 3 * page.uiScale; color: Theme.accent }
                    Column {
                        anchors.left: parent.left; anchors.leftMargin: 14 * page.uiScale
                        anchors.right: parent.right; anchors.rightMargin: 14 * page.uiScale
                        anchors.bottom: parent.bottom; anchors.bottomMargin: 14 * page.uiScale
                        spacing: 0
                        Text {
                            text: String(index + 1)
                            color: Theme.fg
                            font.family: Theme.font; font.weight: Font.Light; font.pixelSize: 26 * page.uiScale
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: (modelData.description && modelData.description !== "" ? modelData.description : "Экран") + " · " + modelData.name
                            color: Theme.dim
                            font.family: Theme.font; font.pixelSize: 13 * page.uiScale
                        }
                    }
                    MouseArea {
                        id: om
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: !Displays.pendingRevert
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.selectOutput(modelData.name)
                    }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.name + " " + modelData.description
                    Accessible.checked: on
                }
            }
        }

        Heading { visible: page.ready; text: "Изображение"; uiScale: page.uiScale }
        SettingsCard {
            visible: page.ready
            uiScale: page.uiScale
            enabled: !Displays.pendingRevert && !Displays.busy

            SettingRow {
                uiScale: page.uiScale
                title: "Разрешение"
                description: {
                    for (const r of page.resolutions) if (r.preferred) return "Рекомендуется " + r.width + " × " + r.height
                    return ""
                }
                Dropdown {
                    uiScale: page.uiScale
                    options: page.resolutions.map(r => ({ id: r.key, name: r.width + " × " + r.height + (r.preferred ? " (рекомендуется)" : "") }))
                    value: page.chosenWidth + "x" + page.chosenHeight
                    onPicked: (id) => { const p = id.split("x"); page.pickResolution(Number(p[0]), Number(p[1])) }
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Частота обновления"
                description: page.refreshes.length > 1 ? "Выше — плавнее, но больше расход батареи" : ""
                Choice {
                    visible: page.refreshes.length <= 4
                    compact: true
                    uiScale: page.uiScale
                    options: page.refreshes.map(m => ({ id: String(m.refresh), name: m.refresh > 0 ? Displays.refreshLabel(m.refresh) : "Авто" }))
                    value: String(page.chosenRefresh)
                    onPicked: (id) => page.chosenRefresh = Number(id)
                }
                Dropdown {
                    visible: page.refreshes.length > 4
                    uiScale: page.uiScale
                    options: page.refreshes.map(m => ({ id: String(m.refresh), name: Displays.refreshLabel(m.refresh) }))
                    value: String(page.chosenRefresh)
                    onPicked: (id) => page.chosenRefresh = Number(id)
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Масштаб"
                description: "Размер текста и окон"
                Choice {
                    compact: true
                    uiScale: page.uiScale
                    options: [
                        { id: "1", name: "100 %" },
                        { id: "1.25", name: "125 %" },
                        { id: "1.5", name: "150 %" },
                        { id: "1.75", name: "175 %" },
                        { id: "2", name: "200 %" }
                    ]
                    value: String(page.chosenScale)
                    onPicked: (id) => page.pickScale(Number(id))
                }
            }
            SettingRow {
                uiScale: page.uiScale
                title: "Ориентация"
                Dropdown {
                    uiScale: page.uiScale
                    options: [
                        { id: "normal", name: "Альбомная" },
                        { id: "90", name: "Книжная" },
                        { id: "180", name: "Альбомная (перевёрнутая)" },
                        { id: "270", name: "Книжная (перевёрнутая)" }
                    ]
                    value: page.chosenTransform
                    onPicked: (id) => page.pickTransform(id)
                }
            }
        }

        Item {
            visible: page.ready
            width: body.width
            height: 72 * page.uiScale
            Text {
                anchors.left: parent.left
                anchors.right: applyBtn.left
                anchors.rightMargin: 20 * page.uiScale
                anchors.verticalCenter: applyBtn.verticalCenter
                wrapMode: Text.WordWrap
                text: Displays.error !== "" ? Displays.error
                    : InputSettings.activeCompositor !== "wayfire"
                      ? "labwc применит параметры сразу, но не сохранит их после выхода из сеанса."
                      : "После применения у вас будет 15 секунд, чтобы оставить новые параметры."
                color: Displays.error !== "" ? Theme.danger : Theme.muted
                font.family: Theme.font
                font.pixelSize: 13 * page.uiScale
            }
            MetroButton {
                id: applyBtn
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.topMargin: 20 * page.uiScale
                uiScale: page.uiScale
                primary: true
                text: "Применить"
                enabled: page.canApply
                onClicked: Displays.apply(page.selected.name, page.chosenWidth,
                                          page.chosenHeight, page.chosenRefresh,
                                          page.chosenScale, page.chosenTransform)
            }
        }

        // Размер Пуска, панели задач и параметров. Масштаб экрана выше меняет
        // всё на мониторе; этот — только интерфейс Tessera, сразу и без отката.
        Heading { text: "Интерфейс Tessera"; uiScale: page.uiScale }
        SettingsCard {
            uiScale: page.uiScale
            SettingRow {
                uiScale: page.uiScale
                title: "Размер интерфейса"
                description: "Пуск, панель задач и параметры. «Авто» учитывает размер и плотность экрана"
                Dropdown {
                    uiScale: page.uiScale
                    readonly property int autoPercent: Math.round(100 * Shell.autoUiScale(
                        Screen.pixelDensity * 25.4, page.Window.window ? page.Window.window.height : 1080))
                    options: [
                        { id: "auto", name: "Авто (" + autoPercent + " %)" },
                        { id: "90", name: "90 %" },
                        { id: "100", name: "100 %" },
                        { id: "110", name: "110 %" },
                        { id: "125", name: "125 %" },
                        { id: "150", name: "150 %" }
                    ]
                    value: String(Store.settings.uiScale || "auto")
                    onPicked: (id) => Store.set("uiScale", id)
                }
            }
        }
    }

    // Полоса подтверждения прикреплена к нижнему краю страницы и не прокручивается.
    Rectangle {
        id: confirmBar
        parent: page
        visible: Displays.pendingRevert
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 84 * page.uiScale
        color: Theme.surface
        focus: visible
        activeFocusOnTab: visible
        Keys.onEscapePressed: Displays.revert()
        Rectangle { width: parent.width; height: Theme.edgeLine; color: Theme.accent }
        Column {
            anchors.left: parent.left
            anchors.leftMargin: 48 * page.uiScale
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2 * page.uiScale
            Text {
                text: "Оставить эти параметры экрана?"
                color: Theme.fg
                font.family: Theme.font; font.weight: Font.Medium; font.pixelSize: 17 * page.uiScale
            }
            Text {
                text: "Прежние вернутся через " + Displays.revertSecondsLeft + " с"
                color: Theme.dim
                font.family: Theme.font; font.pixelSize: 14 * page.uiScale
            }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 48 * page.uiScale
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10 * page.uiScale
            MetroButton { uiScale: page.uiScale; text: "Вернуть"; onClicked: Displays.revert() }
            MetroButton { uiScale: page.uiScale; primary: true; text: "Оставить"; onClicked: Displays.keep() }
        }
    }
}
