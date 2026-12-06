import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Нижняя панель задач в стиле Metro: кнопка Пуска, окна Wayland, быстрые индикаторы и часы.
Window {
    id: bar
    property real uiScale: 1
    property date now: new Date()
    property int menuIndex: -1
    property bool menuMinimized: false
    property bool menuMaximized: false

    width: Screen.width > 0 ? Screen.width : 1920
    height: Math.round(Theme.taskbarBaseHeight * uiScale)
    visible: false
    color: Theme.surface
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus

    Component.onCompleted: {
        Notifications.dnd = (Store.settings.dnd === true)
        Toplevels.configureTaskbarWindow(bar, bar.height)
        bar.visible = true
    }
    onHeightChanged: Toplevels.configureTaskbarWindow(bar, bar.height)

    Connections {
        target: Store
        function onSettingsChanged() { Notifications.dnd = (Store.settings.dnd === true) }
    }

    TaskbarPopover {
        id: popover
        uiScale: bar.uiScale
        barHeight: bar.height
    }

    Timer {
        interval: 1000
        repeat: true
        running: bar.visible
        triggeredOnStart: true
        onTriggered: bar.now = new Date()
    }

    Timer {
        interval: 5000
        repeat: true
        running: bar.visible
        triggeredOnStart: true
        property int tick: 0
        onTriggered: {
            QuickSettings.refresh()
            // Полный опрос NM/BlueZ дорогой (десятки D-Bus вызовов): раз в 30 с,
            // пока открытая панель не обновляет их сама.
            if (tick++ % 6 === 0) {
                NetworkControl.refresh()
                BluetoothControl.refresh()
            }
        }
    }

    function two(n) { return n < 10 ? "0" + n : "" + n }

    function openContextMenu(idx, itemX, isMin, isMax) {
        popover.close()
        menuIndex = idx
        menuMinimized = isMin
        menuMaximized = isMax
        winMenu.x = Math.max(4, Math.min(bar.width - winMenu.width - 4, Math.round(itemX)))
        winMenu.y = Math.max(0, (Screen.height > 0 ? Screen.height : 1080) - bar.height - winMenu.height - 4)
        winMenu.visible = true
    }

    // Верхняя тонкая линия-разделитель
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Theme.line
    }

    // Кнопка «Пуск» слева
    Rectangle {
        id: startBtn
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Math.round(54 * bar.uiScale)
        color: startMouse.containsMouse ? Theme.accent : "transparent"
        Behavior on color { ColorAnimation { duration: 120 } }

        Rectangle {
            id: startPulse
            anchors.fill: parent
            color: Theme.fg
            opacity: 0
            NumberAnimation {
                id: startPulseAnim
                target: startPulse
                property: "opacity"
                from: 0.35
                to: 0
                duration: 220
                easing.type: Theme.easeOut
            }
        }

        Grid {
            anchors.centerIn: parent
            columns: 2
            spacing: Math.max(2, Math.round(2 * bar.uiScale))
            readonly property real tileSz: Math.round(8 * bar.uiScale)
            scale: startMouse.pressed ? 0.86 : 1.0
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Theme.easeOut } }

            Rectangle { width: parent.tileSz; height: width; color: Theme.fg }
            Rectangle { width: parent.tileSz; height: width; color: Theme.fg }
            Rectangle { width: parent.tileSz; height: width; color: Theme.fg }
            Rectangle { width: parent.tileSz; height: width; color: startMouse.containsMouse ? Theme.fg : Theme.accent }
        }

        MouseArea {
            id: startMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                startPulseAnim.restart()
                Shell.toggle()
            }
        }
        Accessible.role: Accessible.Button
        Accessible.name: "Пуск"
    }

    // Список открытых окон
    ListView {
        id: taskList
        anchors.left: startBtn.right
        anchors.leftMargin: Math.round(4 * bar.uiScale)
        anchors.right: statusArea.left
        anchors.rightMargin: Math.round(8 * bar.uiScale)
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        orientation: ListView.Horizontal
        spacing: Math.round(2 * bar.uiScale)
        clip: true
        model: Toplevels

        delegate: Item {
            id: taskItem
            required property int index
            required property string title
            required property string appId
            required property string iconName
            required property bool active
            required property bool minimized
            required property bool maximized
            property bool wasMinimized: false

            Component.onCompleted: wasMinimized = minimized
            onMinimizedChanged: {
                if (!wasMinimized && minimized) minPulseAnim.restart()
                wasMinimized = minimized
            }

            height: taskList.height
            width: Math.min(Math.round(210 * bar.uiScale),
                            Math.max(Math.round(112 * bar.uiScale),
                                     (taskList.width - Math.max(0, Toplevels.count - 1) * taskList.spacing) / Math.max(1, Toplevels.count)))

            Rectangle {
                anchors.fill: parent
                color: taskItem.active ? Qt.rgba(1, 1, 1, 0.14)
                     : taskMouse.containsMouse ? Theme.surfaceRaised
                     : "transparent"
                Behavior on color { ColorAnimation { duration: 120 } }
            }

            // Импульс при сворачивании окна на панель задач
            Rectangle {
                id: minPulse
                anchors.fill: parent
                color: Theme.accent
                opacity: 0
                SequentialAnimation {
                    id: minPulseAnim
                    NumberAnimation { target: minPulse; property: "opacity"; from: 0.35; to: 0; duration: 260; easing.type: Easing.OutQuad }
                }
            }

            // Полоса активного окна снизу в цвете акцента Metro
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: Math.max(2, Math.round((taskItem.active ? 3 : 2) * bar.uiScale))
                color: taskItem.active ? Theme.accent : (taskItem.minimized ? "transparent" : Qt.rgba(1, 1, 1, 0.35))
            }

            Row {
                anchors.fill: parent
                anchors.leftMargin: Math.round(10 * bar.uiScale)
                anchors.rightMargin: Math.round(10 * bar.uiScale)
                spacing: Math.round(8 * bar.uiScale)
                opacity: taskItem.minimized && !taskItem.active ? 0.58 : 1.0

                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(20 * bar.uiScale)
                    height: width
                    source: Theme.iconUrl(taskItem.iconName)
                    sourceSize: Qt.size(Math.round(32 * bar.uiScale), Math.round(32 * bar.uiScale))
                    smooth: true
                    mipmap: true
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - Math.round(28 * bar.uiScale))
                    text: taskItem.title || taskItem.appId || "Окно"
                    color: taskItem.active ? Theme.fg : Qt.rgba(1, 1, 1, 0.85)
                    font.family: Theme.font
                    font.weight: taskItem.active ? Font.DemiBold : Font.Normal
                    font.pixelSize: Math.round(15 * bar.uiScale)
                    elide: Text.ElideRight
                }
            }

            MouseArea {
                id: taskMouse
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                cursorShape: Qt.PointingHandCursor
                onClicked: (m) => {
                    if (m.button === Qt.LeftButton) {
                        Toplevels.toggleMinimize(taskItem.index)
                    } else if (m.button === Qt.MiddleButton) {
                        Toplevels.close(taskItem.index)
                    } else if (m.button === Qt.RightButton) {
                        const pt = taskItem.mapToItem(null, 0, 0)
                        bar.openContextMenu(taskItem.index, pt.x, taskItem.minimized, taskItem.maximized)
                    }
                }
            }

            Accessible.role: Accessible.Button
            Accessible.name: taskItem.title || taskItem.appId
        }
    }

    // Правый блок: трей (SNI), громкость, сеть, Bluetooth, раскладка и часы
    Row {
        id: statusArea
        anchors.right: parent.right
        anchors.rightMargin: Math.round(12 * bar.uiScale)
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        spacing: Math.round(6 * bar.uiScale)

        // Системный трей StatusNotifierItem (SNI)
        Repeater {
            model: Tray
            delegate: Rectangle {
                required property int index
                required property string title
                required property string status
                required property string iconSource
                required property string tooltip

                visible: status !== "Passive"
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: visible ? Math.round(28 * bar.uiScale) : 0
                color: trayMa.containsMouse ? Theme.surfaceRaised : "transparent"

                Image {
                    anchors.centerIn: parent
                    width: Math.round(18 * bar.uiScale)
                    height: width
                    source: iconSource.indexOf("image://") === 0
                          ? iconSource
                          : Theme.iconUrl(iconSource || "application-x-generic")
                    sourceSize: Qt.size(Math.round(32 * bar.uiScale), Math.round(32 * bar.uiScale))
                    smooth: true
                    mipmap: true
                }

                MouseArea {
                    id: trayMa
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                    cursorShape: Qt.PointingHandCursor
                    onClicked: (m) => {
                        winMenu.visible = false
                        popover.close()
                        const pt = parent.mapToItem(null, 0, 0)
                        const gx = Math.round(pt.x)
                        const gy = Math.round((Screen.height > 0 ? Screen.height : 1080) - bar.height)
                        if (m.button === Qt.LeftButton) Tray.activate(index, gx, gy)
                        else if (m.button === Qt.MiddleButton) Tray.secondaryActivate(index, gx, gy)
                        else if (m.button === Qt.RightButton) Tray.contextMenu(index, gx, gy)
                    }
                }

                Accessible.role: Accessible.Button
                Accessible.name: tooltip || title
            }
        }

        // Громкость
        Rectangle {
            visible: QuickSettings.hasVolume
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: volRow.implicitWidth + Math.round(16 * bar.uiScale)
            color: volMouse.containsMouse ? Theme.surfaceRaised : "transparent"

            Row {
                id: volRow
                anchors.centerIn: parent
                spacing: Math.round(5 * bar.uiScale)

                Canvas {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(16 * bar.uiScale)
                    height: width
                    readonly property bool muted: QuickSettings.muted
                    readonly property real vol: QuickSettings.volume
                    onMutedChanged: requestPaint()
                    onVolChanged: requestPaint()
                    onPaint: {
                        const c = getContext("2d"), s = width
                        c.reset()
                        c.fillStyle = "#FFFFFF"
                        c.strokeStyle = "#FFFFFF"
                        c.lineWidth = Math.max(1.2, s * 0.1)
                        c.beginPath()
                        c.moveTo(s * 0.12, s * 0.36)
                        c.lineTo(s * 0.34, s * 0.36)
                        c.lineTo(s * 0.56, s * 0.18)
                        c.lineTo(s * 0.56, s * 0.82)
                        c.lineTo(s * 0.34, s * 0.64)
                        c.lineTo(s * 0.12, s * 0.64)
                        c.closePath()
                        c.fill()
                        if (muted || vol <= 0.01) {
                            c.beginPath()
                            c.moveTo(s * 0.70, s * 0.34); c.lineTo(s * 0.92, s * 0.66)
                            c.moveTo(s * 0.92, s * 0.34); c.lineTo(s * 0.70, s * 0.66)
                            c.stroke()
                        } else {
                            c.beginPath(); c.arc(s * 0.56, s * 0.5, s * 0.22, -0.7, 0.7); c.stroke()
                            if (vol > 0.45) {
                                c.beginPath(); c.arc(s * 0.56, s * 0.5, s * 0.38, -0.7, 0.7); c.stroke()
                            }
                        }
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: QuickSettings.muted ? "Выкл" : Math.round(QuickSettings.volume * 100) + "%"
                    color: QuickSettings.muted ? Theme.dim : Theme.fg
                    font.family: Theme.font
                    font.pixelSize: Math.round(14 * bar.uiScale)
                }
            }

            MouseArea {
                id: volMouse
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                cursorShape: Qt.PointingHandCursor
                onClicked: (m) => {
                    if (m.button === Qt.MiddleButton) QuickSettings.toggleMute()
                    else { winMenu.visible = false; popover.toggle("audio") }
                }
                onWheel: (w) => {
                    const step = w.angleDelta.y > 0 ? 0.05 : -0.05
                    QuickSettings.setVolume(Math.max(0, Math.min(1, QuickSettings.volume + step)))
                }
            }
        }

        // Wi-Fi / Сеть
        Rectangle {
            visible: QuickSettings.hasWifi || NetworkControl.available
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.round(34 * bar.uiScale)
            color: (popover.visible && popover.mode === "wifi") ? Theme.surfaceHover
                 : wifiMouse.containsMouse ? Theme.surfaceRaised : "transparent"

            Canvas {
                anchors.centerIn: parent
                width: Math.round(16 * bar.uiScale)
                height: width
                readonly property bool on: NetworkControl.available ? NetworkControl.wifiEnabled : QuickSettings.wifi
                onOnChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d"), s = width
                    c.reset()
                    c.strokeStyle = on ? "#FFFFFF" : "#808080"
                    c.fillStyle = on ? "#FFFFFF" : "#808080"
                    c.lineWidth = Math.max(1.2, s * 0.1)
                    c.lineCap = "round"
                    c.beginPath(); c.arc(s * 0.5, s * 0.80, s * 0.08, 0, Math.PI * 2); c.fill()
                    c.beginPath(); c.arc(s * 0.5, s * 0.80, s * 0.28, -Math.PI * 0.78, -Math.PI * 0.22); c.stroke()
                    c.beginPath(); c.arc(s * 0.5, s * 0.80, s * 0.48, -Math.PI * 0.78, -Math.PI * 0.22); c.stroke()
                }
            }

            MouseArea {
                id: wifiMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: { winMenu.visible = false; popover.toggle("wifi") }
            }
            Accessible.role: Accessible.Button
            Accessible.name: "Wi-Fi"
        }

        // Bluetooth
        Rectangle {
            visible: QuickSettings.hasBluetooth || BluetoothControl.available
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.round(30 * bar.uiScale)
            color: (popover.visible && popover.mode === "bluetooth") ? Theme.surfaceHover
                 : btMouse.containsMouse ? Theme.surfaceRaised : "transparent"

            Canvas {
                anchors.centerIn: parent
                width: Math.round(16 * bar.uiScale)
                height: width
                readonly property bool on: BluetoothControl.available ? BluetoothControl.powered : QuickSettings.bluetooth
                onOnChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d"), s = width
                    c.reset()
                    c.strokeStyle = on ? "#FFFFFF" : "#808080"
                    c.lineWidth = Math.max(1.3, s * 0.1)
                    c.lineCap = "square"
                    c.lineJoin = "miter"
                    c.beginPath()
                    c.moveTo(s * 0.30, s * 0.32)
                    c.lineTo(s * 0.72, s * 0.68)
                    c.lineTo(s * 0.50, s * 0.88)
                    c.lineTo(s * 0.50, s * 0.12)
                    c.lineTo(s * 0.72, s * 0.32)
                    c.lineTo(s * 0.30, s * 0.68)
                    c.stroke()
                }
            }

            MouseArea {
                id: btMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: { winMenu.visible = false; popover.toggle("bluetooth") }
            }
            Accessible.role: Accessible.Button
            Accessible.name: "Bluetooth"
        }

        // Переключатель раскладки (EN / RU)
        Rectangle {
            visible: InputSettings.layouts.length > 0
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.round(38 * bar.uiScale)
            color: langMouse.containsMouse ? Theme.surfaceRaised : "transparent"

            Text {
                anchors.centerIn: parent
                text: InputSettings.currentLayoutCode
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.DemiBold
                font.pixelSize: Math.round(14 * bar.uiScale)
            }

            MouseArea {
                id: langMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: InputSettings.nextLayout()
            }

            Accessible.role: Accessible.Button
            Accessible.name: "Раскладка: " + InputSettings.currentLayoutCode
        }

        // Уведомления: колокольчик рядом с часами открывает центр уведомлений.
        // Левый клик по самим часам по-прежнему показывает календарь.
        Rectangle {
            id: notificationsBtn
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.round(30 * bar.uiScale)
            color: notifMouse.containsMouse ? Theme.surfaceRaised : "transparent"

            Canvas {
                anchors.centerIn: parent
                width: Math.round(16 * bar.uiScale)
                height: width
                readonly property bool unread: Notifications.unreadCount > 0
                onUnreadChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d"), s = width
                    c.reset()
                    c.strokeStyle = Notifications.unreadCount > 0 ? "#FFFFFF" : "#B8B8B8"
                    c.lineWidth = Math.max(1.2, s * 0.1)
                    c.lineCap = "round"
                    c.lineJoin = "round"
                    c.beginPath()
                    c.moveTo(s * 0.22, s * 0.66)
                    c.quadraticCurveTo(s * 0.30, s * 0.58, s * 0.30, s * 0.38)
                    c.quadraticCurveTo(s * 0.30, s * 0.18, s * 0.50, s * 0.18)
                    c.quadraticCurveTo(s * 0.70, s * 0.18, s * 0.70, s * 0.38)
                    c.quadraticCurveTo(s * 0.70, s * 0.58, s * 0.78, s * 0.66)
                    c.closePath()
                    c.stroke()
                    c.beginPath()
                    c.moveTo(s * 0.42, s * 0.78)
                    c.quadraticCurveTo(s * 0.50, s * 0.92, s * 0.58, s * 0.78)
                    c.stroke()
                }
            }

            Rectangle {
                visible: Notifications.dnd || Notifications.unreadCount > 0
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Math.round(5 * bar.uiScale)
                width: Math.round(6 * bar.uiScale)
                height: width
                color: Notifications.dnd ? "#FF8C00" : Theme.accent
            }

            MouseArea {
                id: notifMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    winMenu.visible = false
                    popover.close()
                    Shell.openNotifications()
                }
            }

            Accessible.role: Accessible.Button
            Accessible.name: Notifications.unreadCount > 0
                                  ? "Уведомления: " + Notifications.unreadCount + " непрочитанных"
                                  : "Уведомления"
        }

        // Часы и дата + индикатор DND / уведомлений
        Rectangle {
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: clockCol.implicitWidth + Math.round(16 * bar.uiScale)
            color: (popover.visible && popover.mode === "calendar") ? Theme.surfaceHover
                 : clockMouse.containsMouse ? Theme.surfaceRaised : "transparent"

            Column {
                id: clockCol
                anchors.centerIn: parent

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: bar.now.getHours() + ":" + bar.two(bar.now.getMinutes())
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: Math.round(15 * bar.uiScale)
                    lineHeight: 1.0
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: bar.two(bar.now.getDate()) + "." + bar.two(bar.now.getMonth() + 1)
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: Math.round(13 * bar.uiScale)
                    lineHeight: 1.0
                }
            }

            Rectangle {
                visible: Notifications.dnd || Notifications.unreadCount > 0
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Math.round(5 * bar.uiScale)
                width: Math.round(6 * bar.uiScale)
                height: width
                color: Notifications.dnd ? "#FF8C00" : Theme.accent
            }

            MouseArea {
                id: clockMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: (mouse) => {
                    // Точка уведомлений в углу часов открывает центр, остальная
                    // площадь часов — календарь.
                    const dot = Math.round(6 * bar.uiScale)
                    const dotX = width - dot - Math.round(5 * bar.uiScale)
                    const dotY = Math.round(5 * bar.uiScale)
                    const dotVisible = Notifications.dnd || Notifications.unreadCount > 0
                    if (dotVisible && mouse.x >= dotX && mouse.y >= dotY
                        && mouse.x <= dotX + dot && mouse.y <= dotY + dot) {
                        winMenu.visible = false
                        popover.close()
                        Shell.openNotifications()
                        return
                    }
                    winMenu.visible = false
                    popover.toggle("calendar")
                }
            }
            Accessible.role: Accessible.Button
            Accessible.name: "Календарь и уведомления"
        }
    }

    // Контекстное меню окна по правому клику
    Window {
        id: winMenu
        transientParent: bar
        width: Math.round(190 * bar.uiScale)
        height: menuCol.implicitHeight + Math.round(8 * bar.uiScale)
        visible: false
        color: Theme.surface
        flags: Qt.Popup | Qt.FramelessWindowHint

        Rectangle {
            anchors.fill: parent
            color: Theme.surface
            border.width: 1
            border.color: Theme.line

            Column {
                id: menuCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter

                Repeater {
                    model: [
                        { id: "activate", text: "Активировать" },
                        { id: "minimize", text: bar.menuMinimized ? "Восстановить" : "Свернуть" },
                        { id: "maximize", text: bar.menuMaximized ? "Обычный размер" : "Развернуть" },
                        { id: "close", text: "Закрыть" }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        width: menuCol.width
                        height: Math.round(34 * bar.uiScale)
                        color: miMouse.containsMouse ? Theme.accent : "transparent"

                        Text {
                            x: Math.round(14 * bar.uiScale)
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.text
                            color: Theme.fg
                            font.family: Theme.font
                            font.pixelSize: Math.round(15 * bar.uiScale)
                        }

                        MouseArea {
                            id: miMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                const idx = bar.menuIndex
                                const act = modelData.id
                                winMenu.visible = false
                                if (act === "activate") Toplevels.activate(idx)
                                else if (act === "minimize") Toplevels.toggleMinimize(idx)
                                else if (act === "maximize") Toplevels.toggleMaximize(idx)
                                else if (act === "close") Toplevels.close(idx)
                            }
                        }
                    }
                }
            }
        }
    }
}
