import QtQuick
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
    contentHeight: body.height + 60 * uiScale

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

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 6 * page.uiScale

        Text {
            visible: !Displays.available && !Displays.busy
            width: body.width
            wrapMode: Text.WordWrap
            text: "Установите wlr-randr, чтобы менять разрешение и частоту"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }
        Text {
            visible: !Displays.available && Displays.busy
            text: "Чтение настроек экрана…"
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 15 * page.uiScale
        }

        Heading {
            visible: Displays.available && Displays.outputs.length > 1
            text: "Монитор"
            uiScale: page.uiScale
        }
        Flow {
            visible: Displays.available && Displays.outputs.length > 1
            width: body.width
            spacing: 8 * page.uiScale
            Repeater {
                model: Displays.outputs
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool on: page.selectedName === modelData.name
                    width: (body.width - 8 * page.uiScale) / 2
                    height: 54 * page.uiScale
                    color: on ? Theme.accent : Theme.surfaceRaised
                    border.width: on ? 0 : 1
                    border.color: Theme.line
                    Column {
                        x: 12 * page.uiScale
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 24 * page.uiScale
                        spacing: 1 * page.uiScale
                        Text {
                            width: parent.width
                            text: modelData.name
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: Font.DemiBold
                            font.pixelSize: 15 * page.uiScale
                            elide: Text.ElideRight
                        }
                        Text {
                            width: parent.width
                            text: modelData.description
                            color: Theme.dim
                            font.family: Theme.font
                            font.pixelSize: 13 * page.uiScale
                            elide: Text.ElideRight
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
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

        Item {
            visible: Displays.available && Displays.outputs.length <= 1 && page.selected !== null
            width: body.width
            height: 26 * page.uiScale
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                text: page.selected ? page.selected.name + " · " + page.selected.description : ""
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: 15 * page.uiScale
                elide: Text.ElideRight
            }
        }

        Item {
            visible: Displays.available && Displays.outputs.length === 0 && !Displays.busy
            width: body.width
            height: 26 * page.uiScale
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "Экраны не найдены"
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: 15 * page.uiScale
            }
        }

        Heading {
            visible: Displays.available && page.selected !== null
            text: "Разрешение"
            uiScale: page.uiScale
        }
        Flow {
            visible: Displays.available && page.selected !== null
            width: body.width
            spacing: 6 * page.uiScale
            Repeater {
                model: page.resolutions
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool on: page.chosenWidth === modelData.width
                        && page.chosenHeight === modelData.height
                    width: (body.width - 12 * page.uiScale) / 3
                    height: 38 * page.uiScale
                    color: on ? Theme.accent : "transparent"
                    border.width: on ? 0 : 1
                    border.color: Theme.faint
                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 10 * page.uiScale
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.width + " × " + modelData.height
                              + (modelData.preferred ? " (рекомендуется)" : "")
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                        elide: Text.ElideRight
                    }
                    MouseArea {
                        anchors.fill: parent
                        enabled: !Displays.pendingRevert
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.pickResolution(modelData.width, modelData.height)
                    }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.width + " на " + modelData.height
                    Accessible.checked: on
                }
            }
        }

        Heading {
            visible: Displays.available && page.selected !== null
            text: "Частота обновления"
            uiScale: page.uiScale
        }
        Flow {
            visible: Displays.available && page.selected !== null
            width: body.width
            spacing: 6 * page.uiScale
            Repeater {
                model: page.refreshes
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool on: Math.abs(page.chosenRefresh - modelData.refresh) < 0.0005
                    width: (body.width - 18 * page.uiScale) / 4
                    height: 38 * page.uiScale
                    color: on ? Theme.accent : "transparent"
                    border.width: on ? 0 : 1
                    border.color: Theme.faint
                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 8 * page.uiScale
                        horizontalAlignment: Text.AlignHCenter
                        text: Displays.refreshLabel(modelData.refresh)
                        color: Theme.fg
                        font.family: Theme.font
                        font.pixelSize: 14 * page.uiScale
                        elide: Text.ElideRight
                    }
                    MouseArea {
                        anchors.fill: parent
                        enabled: !Displays.pendingRevert
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.chosenRefresh = modelData.refresh
                    }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: Displays.refreshLabel(modelData.refresh)
                    Accessible.checked: on
                }
            }
        }

        Heading {
            visible: Displays.available && page.selected !== null
            text: "Масштаб"
            uiScale: page.uiScale
        }
        Choice {
            visible: Displays.available && page.selected !== null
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

        Heading {
            visible: Displays.available && page.selected !== null
            text: "Ориентация"
            uiScale: page.uiScale
        }
        Choice {
            visible: Displays.available && page.selected !== null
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

        Row {
            visible: Displays.available && page.selected !== null
            topPadding: 12 * page.uiScale
            spacing: 12 * page.uiScale
            MetroButton {
                uiScale: page.uiScale
                text: "Применить"
                enabled: page.canApply
                onClicked: Displays.apply(page.selected.name, page.chosenWidth,
                                          page.chosenHeight, page.chosenRefresh,
                                          page.chosenScale, page.chosenTransform)
            }
        }

        Text {
            visible: Displays.available && page.selected !== null
                     && InputSettings.activeCompositor !== "wayfire"
            width: body.width
            wrapMode: Text.WordWrap
            topPadding: 4 * page.uiScale
            text: "labwc применяет параметры сразу, но не сохраняет их после выхода из сеанса."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 13 * page.uiScale
        }

        Text {
            visible: Displays.error !== ""
            width: body.width
            wrapMode: Text.WordWrap
            topPadding: 6 * page.uiScale
            text: Displays.error
            color: Theme.danger
            font.family: Theme.font
            font.pixelSize: 13 * page.uiScale
        }

        Rectangle {
            id: confirmBar
            visible: Displays.pendingRevert
            width: body.width
            height: confirmColumn.height + 24 * page.uiScale
            color: Theme.surfaceRaised
            border.width: 1
            border.color: Theme.line
            focus: visible
            activeFocusOnTab: visible
            Keys.onEscapePressed: Displays.revert()

            Rectangle {
                width: Theme.edgeLine * page.uiScale
                height: parent.height
                color: Theme.accent
            }
            Column {
                id: confirmColumn
                x: 16 * page.uiScale
                y: 12 * page.uiScale
                width: parent.width - 32 * page.uiScale
                spacing: 6 * page.uiScale
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: "Оставить эти параметры экрана?"
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: 16 * page.uiScale
                }
                Text {
                    text: "Возврат через " + Displays.revertSecondsLeft + " с"
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 13 * page.uiScale
                }
                Row {
                    spacing: 8 * page.uiScale
                    MetroButton {
                        uiScale: page.uiScale
                        text: "Оставить"
                        onClicked: Displays.keep()
                    }
                    MetroButton {
                        uiScale: page.uiScale
                        text: "Вернуть"
                        onClicked: Displays.revert()
                    }
                }
            }
        }
    }
}
