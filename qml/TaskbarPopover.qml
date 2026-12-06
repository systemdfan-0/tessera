import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core
import "controls"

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
    height: Math.min(Math.round(760 * uiScale), Math.max(Math.round(220 * uiScale), headerBar.height + contentCol.implicitHeight + Math.round(32 * uiScale)))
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

    // Карточка пустого/недоступного состояния: одна фраза и, если есть, действие.
    component EmptyCard: SettingsCard {
        id: ec
        property string message
        property string actionText: ""
        signal actionClicked()

        Item {
            width: parent.width
            height: Math.max(Math.round(68 * ec.uiScale), msg.implicitHeight + Math.round(32 * ec.uiScale))
            Text {
                id: msg
                anchors.left: parent.left
                anchors.leftMargin: Math.round(16 * ec.uiScale)
                anchors.right: ec.actionText !== "" ? actionBtn.left : parent.right
                anchors.rightMargin: Math.round(16 * ec.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                wrapMode: Text.WordWrap
                text: ec.message
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(14 * ec.uiScale)
            }
            MetroButton {
                id: actionBtn
                visible: ec.actionText !== ""
                anchors.right: parent.right
                anchors.rightMargin: Math.round(16 * ec.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                uiScale: ec.uiScale
                text: ec.actionText
                onClicked: ec.actionClicked()
            }
        }
    }

    // Строка звука: название, ползунок с кнопкой mute и проценты справа.
    component VolumeRow: Item {
        id: vr
        property real uiScale: popover.uiScale
        property string label: ""
        property real volume: 0
        property bool muted: false
        property bool current: false
        property bool isDevice: false
        property real maxVal: 1.0
        signal moved(real v)
        signal muteToggled()
        signal activated()

        width: parent ? parent.width : 300
        height: Math.round(94 * uiScale)

        MouseArea {
            id: rowMa
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: vr.isDevice && !vr.current ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: if (vr.isDevice && !vr.current) vr.activated()
        }
        Rectangle {
            visible: vr.y > 0
            width: parent.width; height: 1
            color: Theme.line
        }
        Rectangle {
            anchors.fill: parent
            anchors.topMargin: vr.y > 0 ? 1 : 0
            color: rowMa.containsMouse ? Theme.surfaceHover : (vr.current ? Theme.surfaceRaised : "transparent")
        }
        Rectangle {
            visible: vr.current
            width: Math.round(3 * vr.uiScale); height: parent.height
            color: Theme.accent
        }
        Text {
            id: labelText
            x: Math.round(16 * vr.uiScale); y: Math.round(12 * vr.uiScale)
            width: parent.width - x - (vr.isDevice && !vr.current ? useBtn.width + Math.round(28 * vr.uiScale) : Math.round(28 * vr.uiScale))
            text: vr.label
            elide: Text.ElideRight
            color: Theme.fg
            font.family: Theme.font
            font.weight: vr.current ? Font.Medium : Font.Normal
            font.pixelSize: Math.round(15 * vr.uiScale)
        }
        Text {
            visible: vr.current
            x: labelText.x
            y: labelText.y + labelText.implicitHeight + Math.round(1 * vr.uiScale)
            width: labelText.width
            text: "По умолчанию"
            elide: Text.ElideRight
            color: Theme.accent
            font.family: Theme.font
            font.pixelSize: Math.round(13 * vr.uiScale)
        }
        MetroButton {
            id: useBtn
            visible: vr.isDevice && !vr.current
            anchors.right: parent.right
            anchors.rightMargin: Math.round(16 * vr.uiScale)
            y: Math.round(8 * vr.uiScale)
            height: Math.round(30 * vr.uiScale)
            uiScale: vr.uiScale
            text: "Основное"
            onClicked: vr.activated()
        }
        Row {
            x: Math.round(16 * vr.uiScale)
            width: parent.width - Math.round(32 * vr.uiScale)
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Math.round(12 * vr.uiScale)
            spacing: Math.round(8 * vr.uiScale)
            MuteButton {
                id: muteBtn
                anchors.verticalCenter: parent.verticalCenter
                uiScale: vr.uiScale
                muted: vr.muted
                volume: vr.volume
                onClicked: vr.muteToggled()
            }
            Slider {
                anchors.verticalCenter: parent.verticalCenter
                uiScale: vr.uiScale
                width: parent.width - muteBtn.width - pct.width - 2 * parent.spacing
                value: vr.volume
                maxVal: vr.maxVal
                muted: vr.muted
                onMoved: (v) => vr.moved(v)
            }
            Text {
                id: pct
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(64 * vr.uiScale)
                horizontalAlignment: Text.AlignRight
                text: vr.muted ? "Без звука" : Math.round(vr.volume * 100) + "%"
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(13 * vr.uiScale)
            }
        }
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
            GlyphButton {
                anchors.right: parent.right
                anchors.rightMargin: Math.round(10 * popover.uiScale)
                anchors.verticalCenter: parent.verticalCenter
                uiScale: popover.uiScale
                glyph: "✕"
                accessibleName: "Закрыть панель"
                onClicked: popover.close()
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.line
            }
        }

        Flickable {
            id: bodyFlick
            anchors.top: headerBar.bottom
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: Math.round(16 * popover.uiScale)
            anchors.topMargin: Math.round(12 * popover.uiScale)
            contentWidth: width
            contentHeight: contentCol.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: contentCol
                width: bodyFlick.width
                spacing: 0

                // ==================== ЗВУК ====================
                Column {
                    visible: popover.mode === "audio"
                    width: parent.width
                    spacing: 0

                    Heading { uiScale: popover.uiScale; text: "Основной вывод" }
                    SettingsCard {
                        visible: QuickSettings.hasVolume
                        uiScale: popover.uiScale
                        VolumeRow {
                            label: "Основной вывод"
                            current: true
                            volume: QuickSettings.volume
                            muted: QuickSettings.muted
                            onMoved: (v) => QuickSettings.setVolume(v)
                            onMuteToggled: {
                                // Один переключатель: QuickSettings и AudioMixer управляют одним и тем же sink.
                                QuickSettings.toggleMute()
                                AudioMixer.refresh()
                            }
                        }
                    }
                    EmptyCard {
                        visible: !QuickSettings.hasVolume
                        uiScale: popover.uiScale
                        message: "Звук недоступен: нет активного устройства вывода."
                        actionText: "Обновить"
                        onActionClicked: { QuickSettings.refresh(); AudioMixer.refresh() }
                    }

                    Heading { uiScale: popover.uiScale; text: "Устройства вывода" }
                    SettingsCard {
                        visible: AudioMixer.available && AudioMixer.sinks.length > 0
                        uiScale: popover.uiScale
                        Repeater {
                            model: popover.mode === "audio" ? popover.sinkKeys : []
                            delegate: VolumeRow {
                                required property var modelData
                                readonly property var entry: popover.findBy(AudioMixer.sinks, "id", modelData) || ({})
                                isDevice: true
                                label: entry.description
                                current: !!entry.isDefault
                                volume: entry.volume
                                muted: entry.muted
                                onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                                onMuteToggled: AudioMixer.toggleNodeMute(entry.id)
                                onActivated: AudioMixer.setDefaultSink(entry.id)
                            }
                        }
                    }
                    EmptyCard {
                        visible: !AudioMixer.available
                        uiScale: popover.uiScale
                        message: "PipeWire (pw-dump / wpctl) недоступен на этой системе."
                        actionText: "Обновить"
                        onActionClicked: AudioMixer.refresh()
                    }
                    EmptyCard {
                        visible: AudioMixer.available && AudioMixer.sinks.length === 0
                        uiScale: popover.uiScale
                        message: "Устройства вывода не найдены."
                        actionText: "Обновить"
                        onActionClicked: AudioMixer.refresh()
                    }

                    Heading { visible: AudioMixer.available; uiScale: popover.uiScale; text: "Устройства ввода" }
                    SettingsCard {
                        visible: AudioMixer.available && AudioMixer.sources.length > 0
                        uiScale: popover.uiScale
                        Repeater {
                            model: popover.mode === "audio" ? popover.sourceKeys : []
                            delegate: VolumeRow {
                                required property var modelData
                                readonly property var entry: popover.findBy(AudioMixer.sources, "id", modelData) || ({})
                                isDevice: true
                                label: entry.description
                                current: !!entry.isDefault
                                volume: entry.volume
                                muted: entry.muted
                                onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                                onMuteToggled: AudioMixer.toggleNodeMute(entry.id)
                                onActivated: AudioMixer.setDefaultSource(entry.id)
                            }
                        }
                    }
                    EmptyCard {
                        visible: AudioMixer.available && AudioMixer.sources.length === 0
                        uiScale: popover.uiScale
                        message: "Микрофоны не найдены."
                        actionText: "Обновить"
                        onActionClicked: AudioMixer.refresh()
                    }

                    Heading { visible: AudioMixer.available; uiScale: popover.uiScale; text: "Громкость приложений" }
                    SettingsCard {
                        visible: AudioMixer.available && AudioMixer.streams.length > 0
                        uiScale: popover.uiScale
                        Repeater {
                            model: popover.mode === "audio" ? popover.streamKeys : []
                            delegate: VolumeRow {
                                required property var modelData
                                readonly property var entry: popover.findBy(AudioMixer.streams, "id", modelData) || ({})
                                label: entry.name + (entry.mediaName ? " · " + entry.mediaName : "")
                                volume: entry.volume
                                muted: entry.muted
                                maxVal: 1.5
                                onMoved: (v) => AudioMixer.setNodeVolume(entry.id, v)
                                onMuteToggled: AudioMixer.toggleNodeMute(entry.id)
                            }
                        }
                    }
                    EmptyCard {
                        visible: AudioMixer.available && AudioMixer.streams.length === 0
                        uiScale: popover.uiScale
                        message: "Нет активных аудиопотоков."
                    }
                }

                // ==================== WI-FI ====================
                Column {
                    visible: popover.mode === "wifi"
                    width: parent.width
                    spacing: 0

                    Heading { uiScale: popover.uiScale; text: "Сеть" }
                    SettingsCard {
                        visible: NetworkControl.available
                        uiScale: popover.uiScale
                        enabled: NetworkControl.available
                        SettingRow {
                            uiScale: popover.uiScale
                            title: "Wi-Fi"
                            description: NetworkControl.wifiEnabled ? "Беспроводная сеть включена" : "Беспроводная сеть выключена"
                            Toggle {
                                uiScale: popover.uiScale
                                checked: NetworkControl.wifiEnabled
                                onToggled: (v) => NetworkControl.setWifiEnabled(v)
                            }
                        }
                        SettingRow {
                            uiScale: popover.uiScale
                            title: "Поиск сетей"
                            description: NetworkControl.scanning ? "Идёт поиск…" : "Обновить список доступных сетей"
                            MetroButton {
                                uiScale: popover.uiScale
                                text: NetworkControl.scanning ? "Поиск…" : "Найти"
                                enabled: !NetworkControl.scanning
                                onClicked: NetworkControl.scan()
                            }
                        }
                        SettingRow {
                            visible: NetworkControl.activeSsid !== ""
                            uiScale: popover.uiScale
                            title: "Подключено"
                            description: NetworkControl.activeSsid
                            MetroButton {
                                uiScale: popover.uiScale
                                text: "Отключить"
                                onClicked: NetworkControl.disconnectWifi()
                            }
                        }
                    }
                    EmptyCard {
                        visible: !NetworkControl.available
                        uiScale: popover.uiScale
                        message: "NetworkManager недоступен на системной шине."
                        actionText: "Обновить"
                        onActionClicked: NetworkControl.refresh()
                    }
                    Text {
                        visible: NetworkControl.ethernetConnected
                        width: parent.width
                        topPadding: Math.round(10 * popover.uiScale)
                        text: "Проводное подключение (Ethernet) активно"
                        color: Theme.accent
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }
                    Text {
                        visible: NetworkControl.lastError !== ""
                        width: parent.width
                        topPadding: Math.round(10 * popover.uiScale)
                        wrapMode: Text.WordWrap
                        text: NetworkControl.lastError
                        color: Theme.danger
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    // Запрос пароля через SecretAgent
                    Heading {
                        visible: NetworkControl.pendingSecretSsid !== ""
                        uiScale: popover.uiScale
                        text: "Запрос пароля"
                    }
                    SettingsCard {
                        visible: NetworkControl.pendingSecretSsid !== ""
                        uiScale: popover.uiScale
                        Column {
                            width: parent.width
                            padding: Math.round(16 * popover.uiScale)
                            spacing: Math.round(10 * popover.uiScale)
                            Text {
                                width: parent.width
                                wrapMode: Text.WordWrap
                                text: "Пароль для «" + NetworkControl.pendingSecretSsid + "»:"
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: Math.round(14 * popover.uiScale)
                            }
                            Rectangle {
                                width: parent.width
                                height: Math.round(36 * popover.uiScale)
                                color: Theme.well
                                border.width: 1
                                border.color: NetworkControl.pendingSecretSsid !== "" && agentInput.activeFocus ? Theme.accent : Theme.lineStrong
                                TextInput {
                                    id: agentInput
                                    anchors.fill: parent
                                    anchors.leftMargin: Math.round(10 * popover.uiScale)
                                    anchors.rightMargin: Math.round(10 * popover.uiScale)
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(15 * popover.uiScale)
                                    echoMode: TextInput.Password
                                    onAccepted: { NetworkControl.provideSecret(text); text = "" }
                                }
                                Rectangle {
                                    visible: agentInput.activeFocus
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                    height: Math.round(2 * popover.uiScale)
                                    color: Theme.accent
                                }
                            }
                            Row {
                                spacing: Math.round(8 * popover.uiScale)
                                MetroButton {
                                    uiScale: popover.uiScale
                                    primary: true
                                    text: "Подключить"
                                    onClicked: { NetworkControl.provideSecret(agentInput.text); agentInput.text = "" }
                                }
                                MetroButton {
                                    uiScale: popover.uiScale
                                    text: "Отмена"
                                    onClicked: { agentInput.text = ""; NetworkControl.cancelSecret() }
                                }
                            }
                        }
                    }

                    Heading {
                        visible: NetworkControl.available && NetworkControl.wifiEnabled
                        uiScale: popover.uiScale
                        text: "Доступные сети"
                    }
                    SettingsCard {
                        visible: NetworkControl.available && NetworkControl.wifiEnabled && NetworkControl.accessPoints.length > 0
                        uiScale: popover.uiScale
                        Repeater {
                            model: popover.mode === "wifi" && NetworkControl.wifiEnabled ? popover.apKeys : []
                            delegate: Column {
                                id: apItem
                                required property var modelData
                                required property int index
                                readonly property var entry: popover.findBy(NetworkControl.accessPoints, "ssid", modelData) || ({})
                                readonly property bool expanded: popover.expandedSsid === entry.ssid
                                width: parent.width
                                spacing: 0

                                Rectangle {
                                    width: parent.width
                                    height: Math.round(52 * popover.uiScale)
                                    color: apMa.containsMouse ? Theme.surfaceHover : (entry.active ? Theme.surfaceRaised : "transparent")
                                    Rectangle {
                                        visible: !!entry.active
                                        width: Math.round(3 * popover.uiScale); height: parent.height
                                        color: Theme.accent
                                    }
                                    Rectangle {
                                        visible: apItem.index > 0
                                        anchors.top: parent.top
                                        width: parent.width; height: 1
                                        color: Theme.line
                                    }
                                    Text {
                                        x: Math.round(16 * popover.uiScale)
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - Math.round(112 * popover.uiScale)
                                        text: entry.ssid + (entry.secured ? " 🔒" : "")
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: entry.active ? Font.Medium : Font.Normal
                                        font.pixelSize: Math.round(15 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        anchors.right: parent.right
                                        anchors.rightMargin: Math.round(16 * popover.uiScale)
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: entry.active ? "Подключено" : (entry.strength + "%")
                                        color: entry.active ? Theme.accent : Theme.dim
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(13 * popover.uiScale)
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
                                Column {
                                    visible: apItem.expanded
                                    width: parent.width
                                    padding: Math.round(16 * popover.uiScale)
                                    spacing: Math.round(8 * popover.uiScale)
                                    Rectangle {
                                        width: parent.width
                                        height: Math.round(36 * popover.uiScale)
                                        color: Theme.well
                                        border.width: 1
                                        border.color: passField.activeFocus ? Theme.accent : Theme.lineStrong
                                        TextInput {
                                            id: passField
                                            anchors.fill: parent
                                            anchors.leftMargin: Math.round(10 * popover.uiScale)
                                            anchors.rightMargin: Math.round(10 * popover.uiScale)
                                            verticalAlignment: TextInput.AlignVCenter
                                            color: Theme.fg
                                            font.family: Theme.font
                                            font.pixelSize: Math.round(15 * popover.uiScale)
                                            echoMode: TextInput.Password
                                            onAccepted: {
                                                NetworkControl.connectToNetwork(entry.ssid, entry.apPath, text, true)
                                                text = ""
                                                popover.expandedSsid = ""
                                            }
                                        }
                                        Rectangle {
                                            visible: passField.activeFocus
                                            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                            height: Math.round(2 * popover.uiScale)
                                            color: Theme.accent
                                        }
                                    }
                                    Row {
                                        spacing: Math.round(8 * popover.uiScale)
                                        MetroButton {
                                            uiScale: popover.uiScale
                                            primary: true
                                            text: "Подключить"
                                            onClicked: {
                                                NetworkControl.connectToNetwork(entry.ssid, entry.apPath, passField.text, true)
                                                passField.text = ""
                                                popover.expandedSsid = ""
                                            }
                                        }
                                        MetroButton {
                                            uiScale: popover.uiScale
                                            text: "Отмена"
                                            onClicked: { passField.text = ""; popover.expandedSsid = "" }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    EmptyCard {
                        visible: NetworkControl.available && NetworkControl.wifiEnabled && NetworkControl.accessPoints.length === 0
                        uiScale: popover.uiScale
                        message: NetworkControl.scanning ? "Идёт поиск сетей…" : "Сети Wi-Fi не найдены."
                        actionText: NetworkControl.scanning ? "" : "Найти"
                        onActionClicked: NetworkControl.scan()
                    }
                    EmptyCard {
                        visible: NetworkControl.available && !NetworkControl.wifiEnabled
                        uiScale: popover.uiScale
                        message: "Wi-Fi выключен."
                        actionText: "Включить"
                        onActionClicked: NetworkControl.setWifiEnabled(true)
                    }
                }

                // ==================== BLUETOOTH ====================
                Column {
                    visible: popover.mode === "bluetooth"
                    width: parent.width
                    spacing: 0

                    Heading { uiScale: popover.uiScale; text: "Bluetooth" }
                    SettingsCard {
                        visible: BluetoothControl.available
                        uiScale: popover.uiScale
                        SettingRow {
                            uiScale: popover.uiScale
                            title: "Bluetooth"
                            description: BluetoothControl.powered ? "Адаптер включён" : "Адаптер выключен"
                            Toggle {
                                uiScale: popover.uiScale
                                checked: BluetoothControl.powered
                                onToggled: (v) => BluetoothControl.setPowered(v)
                            }
                        }
                        SettingRow {
                            visible: BluetoothControl.powered
                            uiScale: popover.uiScale
                            title: "Поиск устройств"
                            description: BluetoothControl.discovering ? "Идёт поиск Bluetooth-устройств" : "Найти новые устройства рядом"
                            MetroButton {
                                uiScale: popover.uiScale
                                text: BluetoothControl.discovering ? "Остановить" : "Найти"
                                onClicked: BluetoothControl.setDiscovering(!BluetoothControl.discovering)
                            }
                        }
                    }
                    EmptyCard {
                        visible: !BluetoothControl.available
                        uiScale: popover.uiScale
                        message: "Адаптер Bluetooth (BlueZ) не найден."
                        actionText: "Обновить"
                        onActionClicked: BluetoothControl.refresh()
                    }
                    Text {
                        visible: BluetoothControl.lastError !== ""
                        width: parent.width
                        topPadding: Math.round(10 * popover.uiScale)
                        wrapMode: Text.WordWrap
                        text: BluetoothControl.lastError
                        color: Theme.danger
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * popover.uiScale)
                    }

                    // Подтверждение ПИН-кода при сопряжении
                    Heading {
                        visible: BluetoothControl.confirmPasskey !== ""
                        uiScale: popover.uiScale
                        text: "Подтверждение сопряжения"
                    }
                    SettingsCard {
                        visible: BluetoothControl.confirmPasskey !== ""
                        uiScale: popover.uiScale
                        Column {
                            width: parent.width
                            padding: Math.round(16 * popover.uiScale)
                            spacing: Math.round(10 * popover.uiScale)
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
                                MetroButton {
                                    uiScale: popover.uiScale
                                    primary: true
                                    text: "Подтвердить"
                                    onClicked: BluetoothControl.respondConfirmation(true)
                                }
                                MetroButton {
                                    uiScale: popover.uiScale
                                    text: "Отмена"
                                    onClicked: BluetoothControl.respondConfirmation(false)
                                }
                            }
                        }
                    }

                    Heading {
                        visible: BluetoothControl.available && BluetoothControl.powered
                        uiScale: popover.uiScale
                        text: "Устройства"
                    }
                    SettingsCard {
                        visible: BluetoothControl.available && BluetoothControl.powered && BluetoothControl.devices.length > 0
                        uiScale: popover.uiScale
                        Repeater {
                            model: popover.mode === "bluetooth" && BluetoothControl.powered ? popover.btKeys : []
                            delegate: Rectangle {
                                id: btRow
                                required property var modelData
                                required property int index
                                readonly property var entry: popover.findBy(BluetoothControl.devices, "path", modelData) || ({})
                                width: parent.width
                                height: Math.round(58 * popover.uiScale)
                                color: btRow.entry.connected ? Theme.surfaceRaised : (btMa.containsMouse ? Theme.surfaceHover : "transparent")
                                MouseArea {
                                    id: btMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    acceptedButtons: Qt.NoButton
                                }
                                Rectangle {
                                    visible: !!btRow.entry.connected
                                    width: Math.round(3 * popover.uiScale); height: parent.height
                                    color: Theme.accent
                                }
                                Rectangle {
                                    visible: btRow.index > 0
                                    anchors.top: parent.top
                                    width: parent.width; height: 1
                                    color: Theme.line
                                }
                                Column {
                                    anchors.left: parent.left
                                    anchors.leftMargin: Math.round(16 * popover.uiScale)
                                    anchors.right: actions.left
                                    anchors.rightMargin: Math.round(8 * popover.uiScale)
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Math.round(2 * popover.uiScale)
                                    Text {
                                        width: parent.width
                                        text: btRow.entry.name
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: btRow.entry.connected ? Font.Medium : Font.Normal
                                        font.pixelSize: Math.round(15 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: btRow.entry.connected ? "Подключено" : (btRow.entry.paired ? "Сопряжено" : "Доступно")
                                        color: btRow.entry.connected ? Theme.accent : Theme.dim
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(13 * popover.uiScale)
                                    }
                                }
                                Row {
                                    id: actions
                                    anchors.right: parent.right
                                    anchors.rightMargin: Math.round(12 * popover.uiScale)
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Math.round(6 * popover.uiScale)
                                    MetroButton {
                                        anchors.verticalCenter: parent.verticalCenter
                                        height: Math.round(30 * popover.uiScale)
                                        uiScale: popover.uiScale
                                        text: btRow.entry.connected ? "Откл." : (btRow.entry.paired ? "Подкл." : "Связать")
                                        onClicked: btRow.entry.connected ? BluetoothControl.disconnectDevice(btRow.entry.path)
                                                                           : BluetoothControl.connectDevice(btRow.entry.path)
                                    }
                                    GlyphButton {
                                        visible: !!btRow.entry.paired
                                        anchors.verticalCenter: parent.verticalCenter
                                        uiScale: popover.uiScale
                                        size: Math.round(28 * popover.uiScale)
                                        glyph: "✕"
                                        accessibleName: "Забыть устройство"
                                        onClicked: BluetoothControl.removeDevice(btRow.entry.path)
                                    }
                                }
                            }
                        }
                    }
                    EmptyCard {
                        visible: BluetoothControl.available && !BluetoothControl.powered
                        uiScale: popover.uiScale
                        message: "Bluetooth выключен."
                        actionText: "Включить"
                        onActionClicked: BluetoothControl.setPowered(true)
                    }
                    EmptyCard {
                        visible: BluetoothControl.available && BluetoothControl.powered && BluetoothControl.devices.length === 0
                        uiScale: popover.uiScale
                        message: BluetoothControl.discovering ? "Поиск устройств Bluetooth…" : "Нет устройств — начните поиск."
                        actionText: BluetoothControl.discovering ? "Остановить" : "Найти"
                        onActionClicked: BluetoothControl.setDiscovering(!BluetoothControl.discovering)
                    }
                }

                // ==================== КАЛЕНДАРЬ И DND ====================
                Column {
                    visible: popover.mode === "calendar"
                    width: parent.width
                    spacing: 0

                    Heading { uiScale: popover.uiScale; text: "Сейчас" }
                    SettingsCard {
                        uiScale: popover.uiScale
                        Item {
                            width: parent.width
                            height: Math.round(88 * popover.uiScale)
                            Column {
                                anchors.left: parent.left
                                anchors.leftMargin: Math.round(16 * popover.uiScale)
                                anchors.right: parent.right
                                anchors.rightMargin: Math.round(16 * popover.uiScale)
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Math.round(2 * popover.uiScale)
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: popover.two(popover.now.getHours()) + ":" + popover.two(popover.now.getMinutes()) + ":" + popover.two(popover.now.getSeconds())
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.weight: Font.Light
                                    font.pixelSize: Math.round(30 * popover.uiScale)
                                    lineHeight: 1.0
                                }
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: popover.fullDateRu(popover.now)
                                    color: Theme.dim
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(14 * popover.uiScale)
                                }
                            }
                        }
                        SettingRow {
                            uiScale: popover.uiScale
                            title: "Не беспокоить"
                            description: Notifications.dnd ? "Уведомления скрыты" : "Показывать уведомления"
                            Toggle {
                                uiScale: popover.uiScale
                                checked: Notifications.dnd
                                onToggled: (v) => { Notifications.dnd = v; Store.set("dnd", v) }
                            }
                        }
                    }

                    Heading { uiScale: popover.uiScale; text: "Календарь" }
                    SettingsCard {
                        uiScale: popover.uiScale
                        Item {
                            width: parent.width
                            height: calInner.height + Math.round(32 * popover.uiScale)
                            Item {
                                id: calInner
                                x: Math.round(16 * popover.uiScale)
                                y: Math.round(16 * popover.uiScale)
                                width: parent.width - Math.round(32 * popover.uiScale)
                                height: monthRow.height + Math.round(6 * popover.uiScale) + weekdays.height + Math.round(6 * popover.uiScale) + calGrid.height

                                Row {
                                    id: monthRow
                                    width: parent.width
                                    height: Math.round(30 * popover.uiScale)
                                    spacing: Math.round(6 * popover.uiScale)
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - monthPrev.width - monthNext.width - todayBtn.width - 3 * monthRow.spacing
                                        horizontalAlignment: Text.AlignHCenter
                                        text: popover.monthNameRu(popover.calMonth) + " " + popover.calYear
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: Font.DemiBold
                                        font.pixelSize: Math.round(15 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    GlyphButton {
                                        id: monthPrev
                                        anchors.verticalCenter: parent.verticalCenter
                                        uiScale: popover.uiScale
                                        size: Math.round(30 * popover.uiScale)
                                        outlined: true
                                        glyph: "‹"
                                        accessibleName: "Предыдущий месяц"
                                        onClicked: popover.shiftMonth(-1)
                                    }
                                    GlyphButton {
                                        id: monthNext
                                        anchors.verticalCenter: parent.verticalCenter
                                        uiScale: popover.uiScale
                                        size: Math.round(30 * popover.uiScale)
                                        outlined: true
                                        glyph: "›"
                                        accessibleName: "Следующий месяц"
                                        onClicked: popover.shiftMonth(1)
                                    }
                                    MetroButton {
                                        id: todayBtn
                                        anchors.verticalCenter: parent.verticalCenter
                                        uiScale: popover.uiScale
                                        height: Math.round(30 * popover.uiScale)
                                        text: "Сегодня"
                                        onClicked: {
                                            const t = new Date()
                                            popover.calYear = t.getFullYear()
                                            popover.calMonth = t.getMonth()
                                        }
                                    }
                                }

                                Row {
                                    id: weekdays
                                    anchors.top: monthRow.bottom
                                    anchors.topMargin: Math.round(6 * popover.uiScale)
                                    width: parent.width
                                    Repeater {
                                        model: ["Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"]
                                        delegate: Text {
                                            required property string modelData
                                            width: calInner.width / 7
                                            horizontalAlignment: Text.AlignHCenter
                                            text: modelData
                                            color: Theme.dim
                                            font.family: Theme.font
                                            font.pixelSize: Math.round(13 * popover.uiScale)
                                        }
                                    }
                                }

                                Grid {
                                    id: calGrid
                                    anchors.top: weekdays.bottom
                                    anchors.topMargin: Math.round(6 * popover.uiScale)
                                    width: parent.width
                                    columns: 7
                                    Repeater {
                                        model: popover.mode === "calendar" ? popover.calendarCells(popover.calYear, popover.calMonth) : []
                                        delegate: Rectangle {
                                            required property var modelData
                                            width: calInner.width / 7
                                            height: Math.round(30 * popover.uiScale)
                                            color: modelData.isToday ? Theme.accent : "transparent"
                                            Text {
                                                anchors.centerIn: parent
                                                text: modelData.day
                                                color: modelData.isToday ? Theme.fg : (modelData.inMonth ? Theme.fg : Theme.muted)
                                                font.family: Theme.font
                                                font.weight: modelData.isToday ? Font.DemiBold : Font.Normal
                                                font.pixelSize: Math.round(14 * popover.uiScale)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Heading { uiScale: popover.uiScale; text: "Уведомления" }
                    SettingsCard {
                        visible: Notifications.items.length > 0
                        uiScale: popover.uiScale
                        SettingRow {
                            uiScale: popover.uiScale
                            title: "Уведомления (" + Notifications.items.length + ")"
                            description: "Показаны последние"
                            MetroButton {
                                uiScale: popover.uiScale
                                text: "Очистить"
                                onClicked: Notifications.clearAll()
                            }
                        }
                        Repeater {
                            model: popover.mode === "calendar" ? Notifications.items.slice(0, 4) : []
                            delegate: Item {
                                required property var modelData
                                required property int index
                                width: parent.width
                                height: notifCol.implicitHeight + Math.round(20 * popover.uiScale)
                                Rectangle {
                                    visible: index > 0
                                    width: parent.width; height: 1
                                    color: Theme.line
                                }
                                Column {
                                    id: notifCol
                                    x: Math.round(16 * popover.uiScale)
                                    y: Math.round(10 * popover.uiScale)
                                    width: parent.width - Math.round(32 * popover.uiScale)
                                    spacing: Math.round(2 * popover.uiScale)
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
                    EmptyCard {
                        visible: Notifications.items.length === 0
                        uiScale: popover.uiScale
                        message: "Нет уведомлений."
                    }
                }
            }
        }
    }
}
