import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core
import "controls"

// Центр уведомлений: правая боковая панель на всю высоту над панелью задач.
// Уведомления сгруппированы по приложениям, новые группы сверху. Клик по
// строке — действие по умолчанию, Delete — убрать, Esc — закрыть.
Window {
    id: center
    property real uiScale: 1
    // Для --view notifications: открыться сразу после создания окна.
    property bool autoOpen: false
    // Отладочный маркер для --screenshot: окно накладывается на снимок
    // главного окна у правого края (см. src/main.cpp).
    objectName: "tesseraDebugOverlay"
    readonly property string tesseraOverlayAnchor: "right"
    readonly property int tesseraOverlayMargin: 0

    readonly property int barHeight: Math.round(Theme.taskbarBaseHeight * uiScale)
    readonly property int bottomMargin: Theme.taskbar && !Shell.windowed ? barHeight : 0
    // В сеансе высоту задают layer-shell якоря; в --windowed — экран.
    height: Math.max(Math.round(360 * uiScale),
                     (Screen.height > 0 ? Screen.height : 900) - bottomMargin)

    // Группы приложений: [{ key, appName, appIcon, desktopEntry, items: [{ item, itemIndex, first }] }]
    property var groups: []
    // Раз в минуту пересчитываем «5 мин назад», пока центр открыт.
    property int minuteTick: 0
    Timer { interval: 60000; repeat: true; running: center.visible; onTriggered: center.minuteTick++ }
    // Действие «default» вызывается кликом по строке, кнопкой его не дублируем.
    function buttonActions(n) { return (n.actions || []).filter(a => a.key !== "default").slice(0, 3) }
    // Живые строки уведомлений по плоскому индексу — для стрелок и фокуса.
    property var rowItems: ({})
    // Строка, на которой был клавиатурный фокус: пересборка групп (например,
    // markAllRead через секунду) не должна его терять.
    property int focusIndex: -1

    width: Math.round(400 * uiScale)
    visible: false
    color: "transparent"
    title: "Уведомления"
    flags: Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint

    function applyLayerConfig() {
        Toplevels.configureNotificationCenterWindow(center, bottomMargin)
    }

    function buildGroups(items) {
        const list = items || []
        const out = []
        const byKey = ({})
        let itemIndex = 0
        for (let i = 0; i < list.length; ++i) {
            const n = list[i]
            const key = String(n.desktopEntry || n.appName || "other").toLowerCase()
            let group = byKey[key]
            if (!group) {
                group = {
                    key: key,
                    appName: n.appName || n.desktopEntry || "Приложение",
                    appIcon: n.appIcon || "",
                    desktopEntry: n.desktopEntry || "",
                    items: []
                }
                byKey[key] = group
                out.push(group)
            }
            group.items.push({ item: n, itemIndex: itemIndex++, first: group.items.length === 0 })
        }
        return out
    }

    function rebuild() {
        const keep = focusIndex
        groups = buildGroups(Notifications.items)
        if (visible && keep >= 0 && keep < Notifications.items.length) {
            Qt.callLater(function () {
                if (center.visible) center.focusItem(keep)
            })
        }
    }

    function registerRow(index, object) {
        rowItems[index] = object
    }

    function unregisterRow(index, object) {
        if (rowItems[index] === object) delete rowItems[index]
    }

    function ensureVisible(target) {
        if (!target) return
        const y = target.mapToItem(contentCol, 0, 0).y
        const top = bodyFlick.contentY
        const bottom = top + bodyFlick.height
        if (y < top) bodyFlick.contentY = Math.max(0, y - Math.round(8 * uiScale))
        else if (y + target.height > bottom)
            bodyFlick.contentY = y + target.height - bodyFlick.height + Math.round(8 * uiScale)
    }

    function focusItem(index) {
        if (index < 0 || index >= Notifications.items.length) return
        const target = rowItems[index]
        if (!target) return
        focusIndex = index
        target.forceActiveFocus()
        ensureVisible(target)
    }

    function toggle() {
        if (visible) close()
        else open()
    }

    function open() {
        Notifications.dnd = (Store.settings.dnd === true)
        applyLayerConfig()
        rebuild()
        slideIn.stop()
        slideOut.stop()
        readTimer.stop()
        visible = true
        sheet.x = width
        requestActivate()
        slideIn.restart()
        keyHandler.forceActiveFocus()
        // «Открыл центр — значит, увидел»: помечаем прочитанным через секунду,
        // чтобы акцентные полосы успели показать новое.
        readTimer.restart()
    }

    function close() {
        if (!visible) return
        readTimer.stop()
        slideIn.stop()
        slideOut.restart()
    }

    function activateItem(notif) {
        if (!notif) return
        if (notif.hasDefaultAction) {
            Notifications.invokeAction(notif.id, "default")
            close()
        } else {
            // Действия нет — отмечаем прочитанным, центр оставляем открытым.
            Notifications.invokeAction(notif.id, "default")
        }
    }

    function runAction(notif, key) {
        if (!notif) return
        Notifications.invokeAction(notif.id, key)
        close()
    }

    function clearGroup(group) {
        if (!group) return
        for (let i = 0; i < group.items.length; ++i)
            Notifications.dismiss(group.items[i].item.id)
    }

    Component.onCompleted: {
        Notifications.dnd = (Store.settings.dnd === true)
        rebuild()
        applyLayerConfig()
        if (autoOpen) open()
    }
    onWidthChanged: applyLayerConfig()
    onHeightChanged: applyLayerConfig()
    onActiveChanged: if (!active && visible) closeTimer.restart()

    Connections {
        target: Notifications
        function onChanged() { center.rebuild() }
    }

    Timer {
        id: readTimer
        interval: 1000
        repeat: false
        onTriggered: Notifications.markAllRead()
    }

    Timer {
        id: closeTimer
        interval: 160
        repeat: false
        onTriggered: if (!center.active && center.visible) center.close()
    }

    Shortcut {
        sequence: "Escape"
        enabled: center.visible
        onActivated: center.close()
    }

    Rectangle {
        id: sheet
        width: parent.width
        height: parent.height
        color: Theme.surface

        // Внутренний (левый) край панели отмечен акцентной полосой.
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Theme.edgeLine
            color: Theme.accent
            z: 10
        }
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
            height: 1
            color: Theme.line
            z: 10
        }

        Rectangle {
            id: header
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Math.round(56 * center.uiScale)
            color: "transparent"

            Text {
                x: Math.round(16 * center.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                text: "Уведомления"
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(20 * center.uiScale)
            }

            MetroButton {
                anchors.right: closeButton.left
                anchors.rightMargin: Math.round(8 * center.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                uiScale: center.uiScale
                text: "Очистить все"
                visible: Notifications.items.length > 0
                onClicked: Notifications.clearAll()
            }

            GlyphButton {
                id: closeButton
                anchors.right: parent.right
                anchors.rightMargin: Math.round(12 * center.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                uiScale: center.uiScale
                glyph: "✕"
                accessibleName: "Закрыть центр уведомлений"
                onClicked: center.close()
            }

            Rectangle {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                height: 1
                color: Theme.line
            }
        }

        Flickable {
            id: bodyFlick
            anchors.top: header.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: Math.round(16 * center.uiScale)
            anchors.rightMargin: Math.round(16 * center.uiScale)
            anchors.topMargin: Math.round(12 * center.uiScale)
            contentWidth: width
            contentHeight: contentCol.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: contentCol
                width: bodyFlick.width
                spacing: 0

                // Быстрая строка: «Не беспокоить» и счётчик непрочитанных.
                SettingsCard {
                    width: parent.width
                    uiScale: center.uiScale
                    SettingRow {
                        uiScale: center.uiScale
                        title: "Не беспокоить"
                        description: Notifications.dnd
                                     ? "Уведомления скрыты"
                                     : "Непрочитано: " + Notifications.unreadCount
                        Toggle {
                            uiScale: center.uiScale
                            checked: Notifications.dnd
                            onToggled: (v) => { Notifications.dnd = v; Store.set("dnd", v) }
                        }
                    }
                }

                // Пустое состояние — одна карточка.
                SettingsCard {
                    width: parent.width
                    uiScale: center.uiScale
                    visible: center.groups.length === 0
                    Item {
                        width: parent.width
                        height: Math.round(84 * center.uiScale)
                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Math.round(32 * center.uiScale)
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            text: "Нет новых уведомлений"
                            color: Theme.dim
                            font.family: Theme.font
                            font.pixelSize: Math.round(15 * center.uiScale)
                        }
                    }
                }

                Repeater {
                    model: center.groups
                    delegate: Column {
                        id: groupBlock
                        required property var modelData
                        required property int index
                        readonly property var group: modelData
                        readonly property int firstItemIndex: group.items.length > 0 ? group.items[0].itemIndex : 0
                        width: contentCol.width
                        spacing: Math.round(6 * center.uiScale)

                        Keys.onUpPressed: (e) => {
                            if (group.items.length > 0) center.focusItem(firstItemIndex - 1)
                            e.accepted = true
                        }
                        Keys.onDownPressed: (e) => {
                            if (group.items.length > 0) center.focusItem(firstItemIndex)
                            e.accepted = true
                        }

                        Item {
                            width: parent.width
                            height: Math.round((index === 0 ? 8 : 18) * center.uiScale)
                        }

                        // Заголовок группы: иконка, имя приложения, очистка группы.
                        Item {
                            width: parent.width
                            height: Math.round(34 * center.uiScale)

                            Image {
                                id: appIcon
                                anchors.left: parent.left
                                anchors.leftMargin: Math.round(2 * center.uiScale)
                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.round(24 * center.uiScale)
                                height: width
                                source: Theme.iconUrl(groupBlock.group.appIcon || groupBlock.group.desktopEntry)
                                sourceSize: Qt.size(Math.round(48 * center.uiScale), Math.round(48 * center.uiScale))
                                smooth: true
                                mipmap: true
                            }

                            Text {
                                anchors.left: appIcon.right
                                anchors.leftMargin: Math.round(10 * center.uiScale)
                                anchors.right: groupCount.left
                                anchors.rightMargin: Math.round(8 * center.uiScale)
                                anchors.verticalCenter: parent.verticalCenter
                                text: groupBlock.group.appName
                                color: Theme.fg
                                font.family: Theme.font
                                font.weight: Font.Medium
                                font.pixelSize: Math.round(15 * center.uiScale)
                                elide: Text.ElideRight
                            }

                            Text {
                                id: groupCount
                                anchors.right: clearGroupButton.left
                                anchors.rightMargin: Math.round(6 * center.uiScale)
                                anchors.verticalCenter: parent.verticalCenter
                                text: groupBlock.group.items.length
                                color: Theme.muted
                                font.family: Theme.font
                                font.pixelSize: Math.round(12 * center.uiScale)
                            }

                            GlyphButton {
                                id: clearGroupButton
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                uiScale: center.uiScale
                                size: Math.round(26 * center.uiScale)
                                glyph: "✕"
                                accessibleName: "Очистить группу " + groupBlock.group.appName
                                onClicked: center.clearGroup(groupBlock.group)
                            }
                        }

                        // Строки уведомлений одного приложения.
                        SettingsCard {
                            width: parent.width
                            uiScale: center.uiScale

                            Repeater {
                                model: groupBlock.group.items
                                delegate: Item {
                                    id: itemRow
                                    required property var modelData
                                    readonly property var notif: modelData.item
                                    readonly property int itemIndex: modelData.itemIndex
                                    width: parent.width
                                    height: itemColumn.implicitHeight + Math.round(20 * center.uiScale)
                                    activeFocusOnTab: true

                                    Component.onCompleted: center.registerRow(itemIndex, itemRow)
                                    Component.onDestruction: center.unregisterRow(itemIndex, itemRow)
                                    onActiveFocusChanged: if (activeFocus) center.focusIndex = itemIndex

                                    Keys.onUpPressed: (e) => {
                                        center.focusItem(itemIndex - 1)
                                        e.accepted = true
                                    }
                                    Keys.onDownPressed: (e) => {
                                        center.focusItem(itemIndex + 1)
                                        e.accepted = true
                                    }
                                    Keys.onReturnPressed: (e) => {
                                        center.activateItem(notif)
                                        e.accepted = true
                                    }
                                    Keys.onEnterPressed: (e) => {
                                        center.activateItem(notif)
                                        e.accepted = true
                                    }
                                    Keys.onDeletePressed: (e) => {
                                        Notifications.dismiss(notif.id)
                                        e.accepted = true
                                    }

                                    Rectangle {
                                        anchors.fill: parent
                                        color: rowMa.containsMouse ? Theme.surfaceHover : "transparent"
                                    }

                                    MouseArea {
                                        id: rowMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: center.activateItem(itemRow.notif)
                                    }

                                    Rectangle {
                                        visible: !itemRow.notif.read
                                        width: Math.round(3 * center.uiScale)
                                        height: parent.height
                                        color: Theme.accent
                                    }

                                    Rectangle {
                                        visible: !modelData.first
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        height: 1
                                        color: Theme.line
                                    }

                                    Rectangle {
                                        visible: itemRow.activeFocus
                                        anchors.fill: parent
                                        color: "transparent"
                                        border.width: 1
                                        border.color: Theme.fg
                                    }

                                    Column {
                                        id: itemColumn
                                        x: Math.round(14 * center.uiScale)
                                        y: Math.round(10 * center.uiScale)
                                        width: parent.width - Math.round(28 * center.uiScale)
                                        spacing: Math.round(2 * center.uiScale)

                                        Text {
                                            width: parent.width
                                            text: itemRow.notif.summary || itemRow.notif.appName || "Уведомление"
                                            color: Theme.fg
                                            font.family: Theme.font
                                            font.weight: Font.Medium
                                            font.pixelSize: Math.round(15 * center.uiScale)
                                            elide: Text.ElideRight
                                            textFormat: Text.PlainText
                                        }

                                        Text {
                                            visible: text !== ""
                                            width: parent.width
                                            text: itemRow.notif.body || ""
                                            color: Theme.dim
                                            font.family: Theme.font
                                            font.pixelSize: Math.round(13 * center.uiScale)
                                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                            maximumLineCount: 3
                                            elide: Text.ElideRight
                                            textFormat: Text.PlainText
                                        }

                                        Text {
                                            width: parent.width
                                            text: { void center.minuteTick; return Notifications.relativeTime(itemRow.notif.timestampMs) }
                                            color: Theme.muted
                                            font.family: Theme.font
                                            font.pixelSize: Math.round(12 * center.uiScale)
                                            elide: Text.ElideRight
                                        }

                                        Flow {
                                            width: parent.width
                                            spacing: Math.round(8 * center.uiScale)
                                            visible: center.buttonActions(itemRow.notif).length > 0

                                            Repeater {
                                                model: center.buttonActions(itemRow.notif)
                                                delegate: MetroButton {
                                                    required property var modelData
                                                    uiScale: center.uiScale
                                                    height: Math.round(30 * center.uiScale)
                                                    text: String(modelData.label || modelData.key || "")
                                                    onClicked: center.runAction(itemRow.notif, String(modelData.key || ""))
                                                }
                                            }
                                        }
                                    }

                                    GlyphButton {
                                        anchors.top: parent.top
                                        anchors.right: parent.right
                                        anchors.margins: Math.round(6 * center.uiScale)
                                        uiScale: center.uiScale
                                        size: Math.round(24 * center.uiScale)
                                        glyph: "✕"
                                        accessibleName: "Убрать уведомление"
                                        focusable: false
                                        visible: rowMa.containsMouse || itemRow.activeFocus
                                        onClicked: Notifications.dismiss(itemRow.notif.id)
                                    }

                                    Accessible.role: Accessible.ListItem
                                    Accessible.name: (itemRow.notif.summary || "") + " "
                                                     + (itemRow.notif.body || "")
                                    Accessible.description: Notifications.relativeTime(itemRow.notif.timestampMs)
                                }
                            }
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Math.round(16 * center.uiScale)
                }
            }
        }
    }

    NumberAnimation {
        id: slideIn
        target: sheet
        property: "x"
        from: center.width
        to: 0
        duration: Theme.motionBase
        easing.type: Theme.easeOut
    }
    NumberAnimation {
        id: slideOut
        target: sheet
        property: "x"
        to: center.width
        duration: Theme.motionFast
        easing.type: Theme.easeIn
        onFinished: {
            if (sheet.x >= center.width - 1) {
                center.visible = false
                sheet.x = 0
            }
        }
    }

    // Начальный фокус: Esc и стрелки работают до того, как выбрана строка.
    Item {
        id: keyHandler
        anchors.fill: parent
        focus: true

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Escape) {
                center.close()
                event.accepted = true
            } else if (event.key === Qt.Key_Down) {
                center.focusItem(0)
                event.accepted = true
            } else if (event.key === Qt.Key_Up) {
                center.focusItem(Notifications.items.length - 1)
                event.accepted = true
            }
        }
    }
}
