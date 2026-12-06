import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Всплывающая Metro-панель от правого края панели задач:
// звук (устройства + микшер приложений), Wi-Fi, Bluetooth и календарь с DND/уведомлениями.
Window {
    id: popover
    property real uiScale: 1
    property int barHeight: Math.round(Theme.taskbarBaseHeight * uiScale)
    property string mode: "" // "" | "audio" | "wifi" | "bluetooth" | "calendar"
    property string expandedSsid: ""
    property date now: new Date()
    property int calYear: now.getFullYear()
    property int calMonth: now.getMonth()

    width: Math.round(380 * uiScale)
    height: Math.min(Math.round(540 * uiScale), Math.max(Math.round(220 * uiScale), headerBar.height + contentCol.implicitHeight + Math.round(32 * uiScale)))
    visible: false
    color: Theme.surface
    flags: Qt.FramelessWindowHint | Qt.Tool

    // Стабильные списки ключей для Repeater'ов: делегаты пересоздаются только когда
    // меняется состав элементов, а не их значения (иначе обрывается перетаскивание
    // ползунка и стирается введённый пароль Wi-Fi).
    property var sinkKeys: []
    property var sourceKeys: []
    property var streamKeys: []
    property var apKeys: []
    property var btKeys: []

    function findBy(list, key, value) {
        if (!list) return null
        for (let i = 0; i < list.length; ++i)
            if (list[i][key] === value) return list[i]
        return null
    }
    function syncKeys(name, list, key) {
        const next = (list || []).map(x => x[key])
        const cur = popover[name]
        if (cur.length === next.length && cur.every((v, i) => v === next[i])) return
        popover[name] = next
    }
    function syncAudio() {
        syncKeys("sinkKeys", AudioMixer.sinks, "id")
        syncKeys("sourceKeys", AudioMixer.sources, "id")
        syncKeys("streamKeys", AudioMixer.streams, "id")
    }
    Connections { target: AudioMixer; function onChanged() { popover.syncAudio() } }
    Connections {
        target: NetworkControl
        function onChanged() {
            popover.syncKeys("apKeys", NetworkControl.accessPoints, "ssid")
            // Запрос пароля от NetworkManager показываем, даже если панель закрыта или открыта другая вкладка.
            if (NetworkControl.pendingSecretSsid !== "" && !(popover.visible && popover.mode === "wifi"))
                popover.open("wifi")
        }
    }
    Connections {
        target: BluetoothControl
        function onChanged() {
            popover.syncKeys("btKeys", BluetoothControl.devices, "path")
            if (BluetoothControl.confirmPasskey !== "" && !(popover.visible && popover.mode === "bluetooth"))
                popover.open("bluetooth")
        }
    }
    Component.onCompleted: {
        syncAudio()
        syncKeys("apKeys", NetworkControl.accessPoints, "ssid")
        syncKeys("btKeys", BluetoothControl.devices, "path")
    }

    Shortcut {
        sequence: "Escape"
        enabled: popover.visible
        onActivated: popover.close()
    }

    function applyLayerConfig() {
        // Панель прижата к правому краю экрана и стоит прямо на панели задач.
        Toplevels.configurePopoverWindow(popover, 0, barHeight)
    }

    function open(nextMode) {
        if (nextMode === mode && visible) {
            close()
            return
        }
        mode = nextMode
        expandedSsid = ""
        if (nextMode === "audio") {
            QuickSettings.refresh()
            AudioMixer.refresh()
        } else if (nextMode === "wifi") {
            NetworkControl.refresh()
        } else if (nextMode === "bluetooth") {
            BluetoothControl.refresh()
        } else if (nextMode === "calendar") {
            now = new Date()
            calYear = now.getFullYear()
            calMonth = now.getMonth()
        }
        applyLayerConfig()
        const wasVisible = visible
        visible = true
        if (!wasVisible) { sheet.y = height; slideIn.restart() }
        popover.requestActivate()
    }

    function toggle(nextMode) { open(nextMode) }

    function close() {
        // Не оставляем NetworkManager / BlueZ ждать ответа до их таймаута.
        if (NetworkControl.pendingSecretSsid !== "") NetworkControl.cancelSecret()
        if (BluetoothControl.confirmPasskey !== "") BluetoothControl.respondConfirmation(false)
        visible = false
        mode = ""
        expandedSsid = ""
    }

    onBarHeightChanged: if (visible) applyLayerConfig()

    // Автозакрытие при потере фокуса (кроме случая, когда пользователь вводит пароль Wi-Fi)
    onActiveChanged: {
        if (!active && visible && expandedSsid === "" && NetworkControl.pendingSecretSsid === "" && BluetoothControl.confirmPasskey === "")
            closeTimer.restart()
    }
    Timer {
        id: closeTimer
        interval: 160
        repeat: false
        onTriggered: {
            if (!popover.active && popover.visible)
                popover.close()
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: popover.visible && popover.mode === "calendar"
        onTriggered: popover.now = new Date()
    }

    Timer {
        interval: 3000
        repeat: true
        running: popover.visible && (popover.mode === "audio" || popover.mode === "wifi")
        onTriggered: {
            if (popover.mode === "audio") AudioMixer.refresh()
            else if (popover.mode === "wifi") NetworkControl.refresh()
        }
    }

    function two(n) { return n < 10 ? "0" + n : "" + n }

    function monthNameRu(m) {
        const names = ["Январь", "Февраль", "Март", "Апрель", "Май", "Июнь",
                       "Июль", "Август", "Сентябрь", "Октябрь", "Ноябрь", "Декабрь"]
        return names[m] || ""
    }

    function fullDateRu(d) {
        const months = ["января", "февраля", "марта", "апреля", "мая", "июня",
                        "июля", "августа", "сентября", "октября", "ноября", "декабря"]
        const days = ["воскресенье", "понедельник", "вторник", "среда", "четверг", "пятница", "суббота"]
        return days[d.getDay()] + ", " + d.getDate() + " " + months[d.getMonth()] + " " + d.getFullYear()
    }

    function shiftMonth(delta) {
        let m = calMonth + delta
        let y = calYear
        if (m < 0) { m = 11; y-- }
        else if (m > 11) { m = 0; y++ }
        calYear = y
        calMonth = m
    }

    function calendarCells(year, month) {
        const firstDay = new Date(year, month, 1)
        const offset = (firstDay.getDay() + 6) % 7 // Пн = 0
        const start = new Date(year, month, 1 - offset)
        const today = new Date()
        const out = []
        for (let i = 0; i < 42; i++) {
            const d = new Date(start.getFullYear(), start.getMonth(), start.getDate() + i)
            out.push({
                day: d.getDate(),
                inMonth: d.getMonth() === month,
                isToday: d.getFullYear() === today.getFullYear()
                      && d.getMonth() === today.getMonth()
                      && d.getDate() === today.getDate()
            })
        }
        return out
    }

    component MetroSlider: Item {
        id: ms
        property real value: 0
        property real maxVal: 1.0
        property bool muted: false
        signal moved(real v)
        width: parent ? parent.width : 200
        height: Math.round(28 * popover.uiScale)

        readonly property real ratio: Math.max(0, Math.min(1, value / Math.max(0.01, maxVal)))

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: Math.round(5 * popover.uiScale)
            color: Qt.rgba(1, 1, 1, 0.16)
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: ms.ratio * parent.width
            height: Math.round(5 * popover.uiScale)
            color: ms.muted ? Theme.dim : Theme.accent
        }
        Rectangle {
            x: ms.ratio * (parent.width - width)
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(10 * popover.uiScale)
            height: Math.round(22 * popover.uiScale)
            color: Theme.fg
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            function pick(mx) {
                const r = Math.max(0, Math.min(1, mx / Math.max(1, width)))
                ms.moved(r * ms.maxVal)
            }
            onPressed: (m) => pick(m.x)
            onPositionChanged: (m) => { if (pressed) pick(m.x) }
        }
    }

    component FlatBtn: Rectangle {
        id: fb
        property string label
        property bool active: false
        property bool accentBorder: false
        signal clicked()
        implicitWidth: fbTxt.implicitWidth + Math.round(20 * popover.uiScale)
        height: Math.round(30 * popover.uiScale)
        color: active ? Theme.accent : (fbMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.08))
        border.width: accentBorder ? 1 : 0
        border.color: Theme.accent
        Text {
            id: fbTxt
            anchors.centerIn: parent
            text: fb.label
            color: Theme.fg
            font.family: Theme.font
            font.pixelSize: Math.round(14 * popover.uiScale)
        }
        MouseArea {
            id: fbMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: fb.clicked()
        }
        Accessible.role: Accessible.Button
        Accessible.name: fb.label
    }

    NumberAnimation { id: slideIn; target: sheet; property: "y"; to: 0; duration: Theme.motionBase; easing.type: Easing.OutCubic }

    Rectangle {
        id: sheet
        width: parent.width
        height: parent.height
        color: Theme.surface

        // Край, которым панель прикреплена к панели задач, — полоса акцента.
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: Theme.edgeLine
            color: Theme.accent
            z: 10
        }
        Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: Theme.line; z: 10 }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.line; z: 10 }

        // Шапка панели
        Rectangle {
            id: headerBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Math.round(56 * popover.uiScale)
            color: "transparent"

            Text {
                x: Math.round(16 * popover.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                text: popover.mode === "audio" ? "Звук и микшер"
                    : popover.mode === "wifi" ? "Сеть Wi-Fi"
                    : popover.mode === "bluetooth" ? "Bluetooth"
                    : popover.mode === "calendar" ? "Дата и уведомления"
                    : ""
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: Math.round(20 * popover.uiScale)
            }

            Rectangle {
                anchors.right: parent.right
                anchors.rightMargin: Math.round(10 * popover.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(30 * popover.uiScale)
                height: width
                color: xMouse.containsMouse ? Theme.surfaceHover : "transparent"
                Text {
                    anchors.centerIn: parent
                    text: "✕"
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: Math.round(16 * popover.uiScale)
                }
                MouseArea {
                    id: xMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: popover.close()
                }
                Accessible.role: Accessible.Button
                Accessible.name: "Закрыть панель"
            }
        }

        Flickable {
            id: bodyFlick
            anchors.top: headerBar.bottom
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: Math.round(14 * popover.uiScale)
            contentWidth: width
            contentHeight: contentCol.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: contentCol
                width: bodyFlick.width
                spacing: Math.round(12 * popover.uiScale)

                // ==================== ЗВУК ====================
                Column {
                    visible: popover.mode === "audio"
                    width: parent.width
                    spacing: Math.round(10 * popover.uiScale)

                    // Основная громкость
                    Row {
                        width: parent.width
                        spacing: Math.round(8 * popover.uiScale)
                        Text {
                            width: parent.width - muteAllBtn.width - Math.round(8 * popover.uiScale)
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Основной вывод · " + Math.round(QuickSettings.volume * 100) + "%"
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: Font.DemiBold
                            font.pixelSize: Math.round(15 * popover.uiScale)
                        }
                        FlatBtn {
                            id: muteAllBtn
                            label: QuickSettings.muted ? "Вкл. звук" : "Выкл."
                            active: QuickSettings.muted
                            onClicked: {
                                // Один переключатель: QuickSettings и AudioMixer управляют одним и тем же sink.
                                QuickSettings.toggleMute()
                                AudioMixer.refresh()
                            }
                        }
                    }

                    MetroSlider {
                        width: parent.width
                        value: QuickSettings.volume
                        maxVal: 1.0
                        muted: QuickSettings.muted
                        onMoved: (v) => QuickSettings.setVolume(v)
                    }

                    // Устройства вывода
                    Text {
                        visible: AudioMixer.sinks.length > 0
                        text: "Устройство вывода"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "audio" ? popover.sinkKeys : []
                        delegate: Rectangle {
                            required property var modelData
                            readonly property var entry: popover.findBy(AudioMixer.sinks, "id", modelData) || ({})
                            width: contentCol.width
                            height: Math.round(34 * popover.uiScale)
                            color: entry.isDefault ? Qt.rgba(1, 1, 1, 0.12) : (sinkMa.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent")
                            border.width: entry.isDefault ? 1 : 0
                            border.color: Theme.accent
                            Row {
                                anchors.fill: parent
                                anchors.leftMargin: Math.round(10 * popover.uiScale)
                                anchors.rightMargin: Math.round(10 * popover.uiScale)
                                spacing: Math.round(8 * popover.uiScale)
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Math.round(6 * popover.uiScale)
                                    height: width
                                    color: entry.isDefault ? Theme.accent : Theme.faint
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - Math.round(56 * popover.uiScale)
                                    text: entry.description
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(15 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: Math.round(entry.volume * 100) + "%"
                                    color: Theme.dim
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(14 * popover.uiScale)
                                }
                            }
                            MouseArea {
                                id: sinkMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: AudioMixer.setDefaultSink(entry.id)
                            }
                        }
                    }

                    // Микрофон / ввод
                    Text {
                        visible: AudioMixer.sources.length > 0
                        text: "Устройство ввода (микрофон)"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                        topPadding: Math.round(4 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "audio" ? popover.sourceKeys : []
                        delegate: Column {
                            required property var modelData
                            readonly property var entry: popover.findBy(AudioMixer.sources, "id", modelData) || ({})
                            width: contentCol.width
                            spacing: Math.round(4 * popover.uiScale)
                            Rectangle {
                                width: parent.width
                                height: Math.round(32 * popover.uiScale)
                                color: entry.isDefault ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.04)
                                border.width: entry.isDefault ? 1 : 0
                                border.color: Theme.accent
                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: Math.round(10 * popover.uiScale)
                                    anchors.rightMargin: Math.round(6 * popover.uiScale)
                                    spacing: Math.round(6 * popover.uiScale)
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - micMuteBtn.width - Math.round(8 * popover.uiScale)
                                        text: entry.description
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(14 * popover.uiScale)
                                        elide: Text.ElideRight
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: AudioMixer.setDefaultSource(entry.id) }
                                    }
                                    FlatBtn {
                                        id: micMuteBtn
                                        anchors.verticalCenter: parent.verticalCenter
                                        height: Math.round(24 * popover.uiScale)
                                        label: entry.muted ? "Выкл." : Math.round(entry.volume * 100) + "%"
                                        active: entry.muted
                                        onClicked: AudioMixer.toggleNodeMute(entry.id)
                                    }
                                }
                            }
                            MetroSlider {
                                visible: entry.isDefault
                                width: parent.width
                                value: entry.volume
                                maxVal: 1.0
                                muted: entry.muted
                                onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                            }
                        }
                    }

                    // Микшер приложений
                    Text {
                        text: "Громкость приложений"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                        topPadding: Math.round(4 * popover.uiScale)
                    }
                    Text {
                        visible: AudioMixer.streams.length === 0
                        text: AudioMixer.available ? "Нет активных аудиопотоков" : "PipeWire (pw-dump / wpctl) недоступен"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "audio" ? popover.streamKeys : []
                        delegate: Column {
                            required property var modelData
                            readonly property var entry: popover.findBy(AudioMixer.streams, "id", modelData) || ({})
                            width: contentCol.width
                            spacing: Math.round(3 * popover.uiScale)
                            Row {
                                width: parent.width
                                spacing: Math.round(8 * popover.uiScale)
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - stMute.width - Math.round(8 * popover.uiScale)
                                    text: entry.name + (entry.mediaName ? " · " + entry.mediaName : "")
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(14 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                                FlatBtn {
                                    id: stMute
                                    height: Math.round(24 * popover.uiScale)
                                    label: entry.muted ? "Выкл." : Math.round(entry.volume * 100) + "%"
                                    active: entry.muted
                                    onClicked: AudioMixer.toggleNodeMute(entry.id)
                                }
                            }
                            MetroSlider {
                                width: parent.width
                                value: entry.volume
                                maxVal: 1.5
                                muted: entry.muted
                                onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                            }
                        }
                    }
                }

                // ==================== WI-FI ====================
                Column {
                    visible: popover.mode === "wifi"
                    width: parent.width
                    spacing: Math.round(8 * popover.uiScale)

                    Row {
                        width: parent.width
                        spacing: Math.round(8 * popover.uiScale)
                        FlatBtn {
                            label: NetworkControl.wifiEnabled ? "Wi-Fi: Вкл." : "Wi-Fi: Выкл."
                            active: NetworkControl.wifiEnabled
                            onClicked: NetworkControl.setWifiEnabled(!NetworkControl.wifiEnabled)
                        }
                        FlatBtn {
                            label: NetworkControl.scanning ? "Поиск…" : "Обновить"
                            onClicked: NetworkControl.scan()
                        }
                        FlatBtn {
                            visible: NetworkControl.activeSsid !== ""
                            label: "Отключить"
                            onClicked: NetworkControl.disconnectWifi()
                        }
                    }

                    Text {
                        visible: NetworkControl.ethernetConnected
                        text: "Проводное подключение (Ethernet) активно"
                        color: Theme.accent
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    Text {
                        visible: NetworkControl.lastError !== ""
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: NetworkControl.lastError
                        color: "#FF7B7B"
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    // Запрос пароля через SecretAgent
                    Rectangle {
                        visible: NetworkControl.pendingSecretSsid !== ""
                        width: parent.width
                        height: secretCol.implicitHeight + Math.round(16 * popover.uiScale)
                        color: Qt.rgba(1, 1, 1, 0.08)
                        border.width: 1
                        border.color: Theme.accent
                        Column {
                            id: secretCol
                            anchors.fill: parent
                            anchors.margins: Math.round(8 * popover.uiScale)
                            spacing: Math.round(6 * popover.uiScale)
                            Text {
                                text: "Пароль для «" + NetworkControl.pendingSecretSsid + "»:"
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: Math.round(14 * popover.uiScale)
                            }
                            Rectangle {
                                width: parent.width
                                height: Math.round(30 * popover.uiScale)
                                color: Theme.well
                                border.width: 1
                                border.color: Theme.lineStrong
                                TextInput {
                                    id: agentInput
                                    anchors.fill: parent
                                    anchors.margins: Math.round(6 * popover.uiScale)
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(15 * popover.uiScale)
                                    echoMode: TextInput.Password
                                    onAccepted: { NetworkControl.provideSecret(text); text = "" }
                                }
                            }
                            Row {
                                spacing: Math.round(8 * popover.uiScale)
                                FlatBtn { label: "Отправить"; active: true; onClicked: { NetworkControl.provideSecret(agentInput.text); agentInput.text = "" } }
                                FlatBtn { label: "Отмена"; onClicked: { agentInput.text = ""; NetworkControl.cancelSecret() } }
                            }
                        }
                    }

                    Text {
                        visible: !NetworkControl.available
                        text: "NetworkManager недоступен на системной шине"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    Text {
                        visible: NetworkControl.available && NetworkControl.wifiEnabled && NetworkControl.accessPoints.length === 0
                        text: NetworkControl.scanning ? "Идёт поиск сетей…" : "Сети Wi-Fi не найдены"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    Repeater {
                        model: popover.mode === "wifi" && NetworkControl.wifiEnabled ? popover.apKeys : []
                        delegate: Column {
                            required property var modelData
                            readonly property var entry: popover.findBy(NetworkControl.accessPoints, "ssid", modelData) || ({})
                            readonly property bool expanded: popover.expandedSsid === entry.ssid
                            width: contentCol.width
                            spacing: Math.round(4 * popover.uiScale)

                            Rectangle {
                                width: parent.width
                                height: Math.round(40 * popover.uiScale)
                                color: entry.active ? Qt.rgba(1, 1, 1, 0.12) : (apMa.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.04))
                                border.width: entry.active ? 1 : 0
                                border.color: Theme.accent

                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: Math.round(10 * popover.uiScale)
                                    anchors.rightMargin: Math.round(10 * popover.uiScale)
                                    spacing: Math.round(8 * popover.uiScale)
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - Math.round(92 * popover.uiScale)
                                        text: entry.ssid + (entry.secured ? " 🔒" : "")
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: entry.active ? Font.DemiBold : Font.Normal
                                        font.pixelSize: Math.round(15 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: entry.active ? "Подключено" : (entry.strength + "%")
                                        color: entry.active ? Theme.accent : Theme.dim
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(13 * popover.uiScale)
                                    }
                                }

                                MouseArea {
                                    id: apMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (entry.active) return
                                        if (!entry.secured || entry.saved) {
                                            popover.expandedSsid = ""
                                            NetworkControl.connectToNetwork(entry.ssid, entry.apPath, "", entry.secured)
                                        } else {
                                            popover.expandedSsid = expanded ? "" : entry.ssid
                                            if (popover.expandedSsid === entry.ssid) passField.forceActiveFocus()
                                        }
                                    }
                                }
                            }

                            // Встроенное поле пароля для новой защищённой сети
                            Rectangle {
                                visible: expanded
                                width: parent.width
                                height: Math.round(76 * popover.uiScale)
                                color: Theme.surfaceRaised
                                border.width: 1
                                border.color: Theme.line

                                Column {
                                    anchors.fill: parent
                                    anchors.margins: Math.round(8 * popover.uiScale)
                                    spacing: Math.round(6 * popover.uiScale)
                                    Rectangle {
                                        width: parent.width
                                        height: Math.round(28 * popover.uiScale)
                                        color: Theme.well
                                        border.width: 1
                                        border.color: Theme.accent
                                        TextInput {
                                            id: passField
                                            anchors.fill: parent
                                            anchors.margins: Math.round(5 * popover.uiScale)
                                            color: Theme.fg
                                            font.family: Theme.font
                                            font.pixelSize: Math.round(14 * popover.uiScale)
                                            echoMode: TextInput.Password
                                            onAccepted: {
                                                NetworkControl.connectToNetwork(entry.ssid, entry.apPath, text, true)
                                                text = ""
                                                popover.expandedSsid = ""
                                            }
                                        }
                                    }
                                    Row {
                                        spacing: Math.round(6 * popover.uiScale)
                                        FlatBtn {
                                            height: Math.round(24 * popover.uiScale)
                                            label: "Подключить"
                                            active: true
                                            onClicked: {
                                                NetworkControl.connectToNetwork(entry.ssid, entry.apPath, passField.text, true)
                                                passField.text = ""
                                                popover.expandedSsid = ""
                                            }
                                        }
                                        FlatBtn {
                                            height: Math.round(24 * popover.uiScale)
                                            label: "Отмена"
                                            onClicked: { passField.text = ""; popover.expandedSsid = "" }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ==================== BLUETOOTH ====================
                Column {
                    visible: popover.mode === "bluetooth"
                    width: parent.width
                    spacing: Math.round(8 * popover.uiScale)

                    Row {
                        width: parent.width
                        spacing: Math.round(8 * popover.uiScale)
                        FlatBtn {
                            label: BluetoothControl.powered ? "Bluetooth: Вкл." : "Bluetooth: Выкл."
                            active: BluetoothControl.powered
                            onClicked: BluetoothControl.setPowered(!BluetoothControl.powered)
                        }
                        FlatBtn {
                            visible: BluetoothControl.powered
                            label: BluetoothControl.discovering ? "Остановить поиск" : "Поиск устройств"
                            active: BluetoothControl.discovering
                            onClicked: BluetoothControl.setDiscovering(!BluetoothControl.discovering)
                        }
                    }

                    Text {
                        visible: BluetoothControl.lastError !== ""
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: BluetoothControl.lastError
                        color: "#FF7B7B"
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    // Подтверждение ПИН-кода при сопряжении
                    Rectangle {
                        visible: BluetoothControl.confirmPasskey !== ""
                        width: parent.width
                        height: confirmCol.implicitHeight + Math.round(14 * popover.uiScale)
                        color: Qt.rgba(1, 1, 1, 0.08)
                        border.width: 1
                        border.color: Theme.accent
                        Column {
                            id: confirmCol
                            anchors.fill: parent
                            anchors.margins: Math.round(8 * popover.uiScale)
                            spacing: Math.round(6 * popover.uiScale)
                            Text {
                                width: parent.width
                                wrapMode: Text.WordWrap
                                text: "Сопряжение с " + BluetoothControl.confirmDeviceName + "\nКод: " + BluetoothControl.confirmPasskey
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: Math.round(14 * popover.uiScale)
                            }
                            Row {
                                spacing: Math.round(8 * popover.uiScale)
                                FlatBtn { label: "Подтвердить"; active: true; onClicked: BluetoothControl.respondConfirmation(true) }
                                FlatBtn { label: "Отмена"; onClicked: BluetoothControl.respondConfirmation(false) }
                            }
                        }
                    }

                    Text {
                        visible: !BluetoothControl.available
                        text: "Адаптер Bluetooth (BlueZ) не найден"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    Text {
                        visible: BluetoothControl.available && BluetoothControl.powered && BluetoothControl.devices.length === 0
                        text: BluetoothControl.discovering ? "Поиск устройств Bluetooth…" : "Нет устройств — нажмите «Поиск устройств»"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    Repeater {
                        model: popover.mode === "bluetooth" && BluetoothControl.powered ? popover.btKeys : []
                        delegate: Rectangle {
                            required property var modelData
                            readonly property var entry: popover.findBy(BluetoothControl.devices, "path", modelData) || ({})
                            width: contentCol.width
                            height: Math.round(46 * popover.uiScale)
                            color: entry.connected ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.04)
                            border.width: entry.connected ? 1 : 0
                            border.color: Theme.accent

                            Row {
                                anchors.fill: parent
                                anchors.leftMargin: Math.round(10 * popover.uiScale)
                                anchors.rightMargin: Math.round(8 * popover.uiScale)
                                spacing: Math.round(6 * popover.uiScale)

                                Column {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Math.max(0, parent.width - btActBtn.width - (btRmBtn.visible ? btRmBtn.width + Math.round(6 * popover.uiScale) : 0) - Math.round(12 * popover.uiScale))
                                    Text {
                                        width: parent.width
                                        text: entry.name
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: entry.connected ? Font.DemiBold : Font.Normal
                                        font.pixelSize: Math.round(15 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: entry.connected ? "Подключено" : (entry.paired ? "Сопряжено" : "Доступно")
                                        color: entry.connected ? Theme.accent : Theme.dim
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(13 * popover.uiScale)
                                    }
                                }

                                FlatBtn {
                                    id: btActBtn
                                    anchors.verticalCenter: parent.verticalCenter
                                    height: Math.round(26 * popover.uiScale)
                                    label: entry.connected ? "Откл." : (entry.paired ? "Подкл." : "Связать")
                                    active: entry.connected
                                    onClicked: entry.connected ? BluetoothControl.disconnectDevice(entry.path)
                                                                   : BluetoothControl.connectDevice(entry.path)
                                }
                                FlatBtn {
                                    id: btRmBtn
                                    visible: entry.paired
                                    anchors.verticalCenter: parent.verticalCenter
                                    height: Math.round(26 * popover.uiScale)
                                    label: "✕"
                                    onClicked: BluetoothControl.removeDevice(entry.path)
                                }
                            }
                        }
                    }
                }

                // ==================== КАЛЕНДАРЬ И DND ====================
                Column {
                    visible: popover.mode === "calendar"
                    width: parent.width
                    spacing: Math.round(10 * popover.uiScale)

                    Row {
                        width: parent.width
                        spacing: Math.round(8 * popover.uiScale)
                        Column {
                            width: parent.width - dndBtn.width - Math.round(8 * popover.uiScale)
                            Text {
                                text: popover.two(popover.now.getHours()) + ":" + popover.two(popover.now.getMinutes()) + ":" + popover.two(popover.now.getSeconds())
                                color: Theme.fg
                                font.family: Theme.font
                                font.weight: Font.Light
                                font.pixelSize: Math.round(30 * popover.uiScale)
                                lineHeight: 1.0
                            }
                            Text {
                                text: popover.fullDateRu(popover.now)
                                color: Theme.dim
                                font.family: Theme.font
                                font.pixelSize: Math.round(14 * popover.uiScale)
                            }
                        }
                        FlatBtn {
                            id: dndBtn
                            anchors.verticalCenter: parent.verticalCenter
                            label: Notifications.dnd ? "Не беспокоить: Вкл." : "Не беспокоить"
                            active: Notifications.dnd
                            onClicked: {
                                const next = !Notifications.dnd
                                Notifications.dnd = next
                                Store.set("dnd", next)
                            }
                        }
                    }

                    // Навигация месяца
                    Row {
                        width: parent.width
                        spacing: Math.round(6 * popover.uiScale)
                        FlatBtn { label: "‹"; onClicked: popover.shiftMonth(-1) }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - Math.round(156 * popover.uiScale)
                            horizontalAlignment: Text.AlignHCenter
                            text: popover.monthNameRu(popover.calMonth) + " " + popover.calYear
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: Font.DemiBold
                            font.pixelSize: Math.round(16 * popover.uiScale)
                        }
                        FlatBtn { label: "›"; onClicked: popover.shiftMonth(1) }
                        FlatBtn {
                            label: "Сегодня"
                            onClicked: {
                                const t = new Date()
                                popover.calYear = t.getFullYear()
                                popover.calMonth = t.getMonth()
                            }
                        }
                    }

                    // Дни недели
                    Row {
                        width: parent.width
                        Repeater {
                            model: ["Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"]
                            delegate: Text {
                                required property string modelData
                                width: contentCol.width / 7
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData
                                color: Theme.dim
                                font.family: Theme.font
                                font.pixelSize: Math.round(13 * popover.uiScale)
                            }
                        }
                    }

                    // Сетка 6x7
                    Grid {
                        width: parent.width
                        columns: 7
                        Repeater {
                            model: popover.mode === "calendar" ? popover.calendarCells(popover.calYear, popover.calMonth) : []
                            delegate: Rectangle {
                                required property var modelData
                                width: contentCol.width / 7
                                height: Math.round(30 * popover.uiScale)
                                color: modelData.isToday ? Theme.accent : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.day
                                    color: modelData.isToday ? Theme.fg : (modelData.inMonth ? Theme.fg : Qt.rgba(1, 1, 1, 0.30))
                                    font.family: Theme.font
                                    font.weight: modelData.isToday ? Font.DemiBold : Font.Normal
                                    font.pixelSize: Math.round(14 * popover.uiScale)
                                }
                            }
                        }
                    }

                    // Короткий список уведомлений
                    Rectangle { width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.12) }
                    Row {
                        width: parent.width
                        Text {
                            width: parent.width - clrBtn.width - Math.round(8 * popover.uiScale)
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Уведомления (" + Notifications.items.length + ")"
                            color: Theme.dim
                            font.family: Theme.font
                            font.pixelSize: Math.round(14 * popover.uiScale)
                        }
                        FlatBtn {
                            id: clrBtn
                            visible: Notifications.items.length > 0
                            height: Math.round(24 * popover.uiScale)
                            label: "Очистить"
                            onClicked: Notifications.clearAll()
                        }
                    }
                    Text {
                        visible: Notifications.items.length === 0
                        text: "Нет уведомлений"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "calendar" ? Notifications.items.slice(0, 4) : []
                        delegate: Rectangle {
                            required property var modelData
                            width: contentCol.width
                            height: notifCol.implicitHeight + Math.round(10 * popover.uiScale)
                            color: Qt.rgba(1, 1, 1, 0.05)
                            Column {
                                id: notifCol
                                anchors.fill: parent
                                anchors.margins: Math.round(5 * popover.uiScale)
                                Text {
                                    width: parent.width
                                    text: modelData.summary || modelData.appName || "Уведомление"
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Math.round(14 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                                Text {
                                    visible: (modelData.body || "") !== ""
                                    width: parent.width
                                    text: modelData.body || ""
                                    color: Theme.dim
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(13 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
