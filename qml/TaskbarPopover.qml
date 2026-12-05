import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core

// Всплывающая Metro-панель от правого края панели задач:
// звук (устройства + микшер приложений), Wi-Fi, Bluetooth и календарь с DND/уведомлениями.
Window {
    id: popover
    property real uiScale: 1
    property int barHeight: 44
    property string mode: "" // "" | "audio" | "wifi" | "bluetooth" | "calendar"
    property string expandedSsid: ""
    property date now: new Date()
    property int calYear: now.getFullYear()
    property int calMonth: now.getMonth()

    width: Math.round(380 * uiScale)
    height: Math.min(Math.round(540 * uiScale), Math.max(Math.round(220 * uiScale), headerBar.height + contentCol.implicitHeight + Math.round(32 * uiScale)))
    visible: false
    color: "#1D1D1D"
    flags: Qt.FramelessWindowHint | Qt.Tool

    function applyLayerConfig() {
        Toplevels.configurePopoverWindow(popover, Math.round(8 * uiScale), barHeight + Math.round(6 * uiScale))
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
        visible = true
        popover.requestActivate()
    }

    function toggle(nextMode) { open(nextMode) }

    function close() {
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
            font.pixelSize: Math.round(12 * popover.uiScale)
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

    Rectangle {
        anchors.fill: parent
        color: "#1D1D1D"
        border.width: 1
        border.color: "#383838"

        Keys.onEscapePressed: popover.close()

        // Шапка панели
        Rectangle {
            id: headerBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Math.round(52 * popover.uiScale)
            color: Theme.accent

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
                color: xMouse.containsMouse ? Qt.rgba(0, 0, 0, 0.25) : "transparent"
                Text {
                    anchors.centerIn: parent
                    text: "✕"
                    color: Theme.fg
                    font.family: Theme.font
                    font.pixelSize: Math.round(14 * popover.uiScale)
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
                            font.pixelSize: Math.round(13 * popover.uiScale)
                        }
                        FlatBtn {
                            id: muteAllBtn
                            label: QuickSettings.muted ? "Вкл. звук" : "Выкл."
                            active: QuickSettings.muted
                            onClicked: {
                                QuickSettings.toggleMute()
                                if (AudioMixer.defaultSinkId > 0) AudioMixer.toggleNodeMute(AudioMixer.defaultSinkId)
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
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "audio" ? AudioMixer.sinks : []
                        delegate: Rectangle {
                            required property var modelData
                            width: contentCol.width
                            height: Math.round(34 * popover.uiScale)
                            color: modelData.isDefault ? Qt.rgba(1, 1, 1, 0.12) : (sinkMa.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent")
                            border.width: modelData.isDefault ? 1 : 0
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
                                    color: modelData.isDefault ? Theme.accent : Theme.faint
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - Math.round(56 * popover.uiScale)
                                    text: modelData.description
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(13 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: Math.round(modelData.volume * 100) + "%"
                                    color: Theme.dim
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(12 * popover.uiScale)
                                }
                            }
                            MouseArea {
                                id: sinkMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: AudioMixer.setDefaultSink(modelData.id)
                            }
                        }
                    }

                    // Микрофон / ввод
                    Text {
                        visible: AudioMixer.sources.length > 0
                        text: "Устройство ввода (микрофон)"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(12 * popover.uiScale)
                        topPadding: Math.round(4 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "audio" ? AudioMixer.sources : []
                        delegate: Column {
                            required property var modelData
                            width: contentCol.width
                            spacing: Math.round(4 * popover.uiScale)
                            Rectangle {
                                width: parent.width
                                height: Math.round(32 * popover.uiScale)
                                color: modelData.isDefault ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.04)
                                border.width: modelData.isDefault ? 1 : 0
                                border.color: Theme.accent
                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: Math.round(10 * popover.uiScale)
                                    anchors.rightMargin: Math.round(6 * popover.uiScale)
                                    spacing: Math.round(6 * popover.uiScale)
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - micMuteBtn.width - Math.round(8 * popover.uiScale)
                                        text: modelData.description
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(12 * popover.uiScale)
                                        elide: Text.ElideRight
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: AudioMixer.setDefaultSource(modelData.id) }
                                    }
                                    FlatBtn {
                                        id: micMuteBtn
                                        anchors.verticalCenter: parent.verticalCenter
                                        height: Math.round(24 * popover.uiScale)
                                        label: modelData.muted ? "Выкл." : Math.round(modelData.volume * 100) + "%"
                                        active: modelData.muted
                                        onClicked: AudioMixer.toggleNodeMute(modelData.id)
                                    }
                                }
                            }
                            MetroSlider {
                                visible: modelData.isDefault
                                width: parent.width
                                value: modelData.volume
                                maxVal: 1.0
                                muted: modelData.muted
                                onMoved: (v) => AudioMixer.setNodeVolume(modelData.id, v)
                            }
                        }
                    }

                    // Микшер приложений
                    Text {
                        text: "Громкость приложений"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(12 * popover.uiScale)
                        topPadding: Math.round(4 * popover.uiScale)
                    }
                    Text {
                        visible: AudioMixer.streams.length === 0
                        text: AudioMixer.available ? "Нет активных аудиопотоков" : "PipeWire (pw-dump / wpctl) недоступен"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }
                    Repeater {
                        model: popover.mode === "audio" ? AudioMixer.streams : []
                        delegate: Column {
                            required property var modelData
                            width: contentCol.width
                            spacing: Math.round(3 * popover.uiScale)
                            Row {
                                width: parent.width
                                spacing: Math.round(8 * popover.uiScale)
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - stMute.width - Math.round(8 * popover.uiScale)
                                    text: modelData.name + (modelData.mediaName ? " · " + modelData.mediaName : "")
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(12 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                                FlatBtn {
                                    id: stMute
                                    height: Math.round(24 * popover.uiScale)
                                    label: modelData.muted ? "Выкл." : Math.round(modelData.volume * 100) + "%"
                                    active: modelData.muted
                                    onClicked: AudioMixer.toggleNodeMute(modelData.id)
                                }
                            }
                            MetroSlider {
                                width: parent.width
                                value: modelData.volume
                                maxVal: 1.5
                                muted: modelData.muted
                                onMoved: (v) => AudioMixer.setNodeVolume(modelData.id, v)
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
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }

                    Text {
                        visible: NetworkControl.lastError !== ""
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: NetworkControl.lastError
                        color: "#FF7B7B"
                        font.family: Theme.font
                        font.pixelSize: Math.round(12 * popover.uiScale)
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
                                font.pixelSize: Math.round(12 * popover.uiScale)
                            }
                            Rectangle {
                                width: parent.width
                                height: Math.round(30 * popover.uiScale)
                                color: "#121212"
                                border.width: 1
                                border.color: "#4A4A4A"
                                TextInput {
                                    id: agentInput
                                    anchors.fill: parent
                                    anchors.margins: Math.round(6 * popover.uiScale)
                                    color: Theme.fg
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(13 * popover.uiScale)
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
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }

                    Text {
                        visible: NetworkControl.available && NetworkControl.wifiEnabled && NetworkControl.accessPoints.length === 0
                        text: NetworkControl.scanning ? "Идёт поиск сетей…" : "Сети Wi-Fi не найдены"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }

                    Repeater {
                        model: popover.mode === "wifi" && NetworkControl.wifiEnabled ? NetworkControl.accessPoints : []
                        delegate: Column {
                            required property var modelData
                            readonly property bool expanded: popover.expandedSsid === modelData.ssid
                            width: contentCol.width
                            spacing: Math.round(4 * popover.uiScale)

                            Rectangle {
                                width: parent.width
                                height: Math.round(40 * popover.uiScale)
                                color: modelData.active ? Qt.rgba(1, 1, 1, 0.12) : (apMa.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.04))
                                border.width: modelData.active ? 1 : 0
                                border.color: Theme.accent

                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: Math.round(10 * popover.uiScale)
                                    anchors.rightMargin: Math.round(10 * popover.uiScale)
                                    spacing: Math.round(8 * popover.uiScale)
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - Math.round(92 * popover.uiScale)
                                        text: modelData.ssid + (modelData.secured ? " 🔒" : "")
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: modelData.active ? Font.DemiBold : Font.Normal
                                        font.pixelSize: Math.round(13 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.active ? "Подключено" : (modelData.strength + "%")
                                        color: modelData.active ? Theme.accent : Theme.dim
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(11 * popover.uiScale)
                                    }
                                }

                                MouseArea {
                                    id: apMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (modelData.active) return
                                        if (!modelData.secured || modelData.saved) {
                                            popover.expandedSsid = ""
                                            NetworkControl.connectToNetwork(modelData.ssid, modelData.apPath, "", modelData.secured)
                                        } else {
                                            popover.expandedSsid = expanded ? "" : modelData.ssid
                                            if (popover.expandedSsid === modelData.ssid) passField.forceActiveFocus()
                                        }
                                    }
                                }
                            }

                            // Встроенное поле пароля для новой защищённой сети
                            Rectangle {
                                visible: expanded
                                width: parent.width
                                height: Math.round(76 * popover.uiScale)
                                color: "#161616"
                                border.width: 1
                                border.color: "#383838"

                                Column {
                                    anchors.fill: parent
                                    anchors.margins: Math.round(8 * popover.uiScale)
                                    spacing: Math.round(6 * popover.uiScale)
                                    Rectangle {
                                        width: parent.width
                                        height: Math.round(28 * popover.uiScale)
                                        color: "#0F0F0F"
                                        border.width: 1
                                        border.color: Theme.accent
                                        TextInput {
                                            id: passField
                                            anchors.fill: parent
                                            anchors.margins: Math.round(5 * popover.uiScale)
                                            color: Theme.fg
                                            font.family: Theme.font
                                            font.pixelSize: Math.round(12 * popover.uiScale)
                                            echoMode: TextInput.Password
                                            onAccepted: {
                                                NetworkControl.connectToNetwork(modelData.ssid, modelData.apPath, text, true)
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
                                                NetworkControl.connectToNetwork(modelData.ssid, modelData.apPath, passField.text, true)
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
                        font.pixelSize: Math.round(12 * popover.uiScale)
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
                                font.pixelSize: Math.round(12 * popover.uiScale)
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
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }

                    Text {
                        visible: BluetoothControl.available && BluetoothControl.powered && BluetoothControl.devices.length === 0
                        text: BluetoothControl.discovering ? "Поиск устройств Bluetooth…" : "Нет устройств — нажмите «Поиск устройств»"
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(12 * popover.uiScale)
                    }

                    Repeater {
                        model: popover.mode === "bluetooth" && BluetoothControl.powered ? BluetoothControl.devices : []
                        delegate: Rectangle {
                            required property var modelData
                            width: contentCol.width
                            height: Math.round(46 * popover.uiScale)
                            color: modelData.connected ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.04)
                            border.width: modelData.connected ? 1 : 0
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
                                        text: modelData.name
                                        color: Theme.fg
                                        font.family: Theme.font
                                        font.weight: modelData.connected ? Font.DemiBold : Font.Normal
                                        font.pixelSize: Math.round(13 * popover.uiScale)
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: modelData.connected ? "Подключено" : (modelData.paired ? "Сопряжено" : "Доступно")
                                        color: modelData.connected ? Theme.accent : Theme.dim
                                        font.family: Theme.font
                                        font.pixelSize: Math.round(11 * popover.uiScale)
                                    }
                                }

                                FlatBtn {
                                    id: btActBtn
                                    anchors.verticalCenter: parent.verticalCenter
                                    height: Math.round(26 * popover.uiScale)
                                    label: modelData.connected ? "Откл." : (modelData.paired ? "Подкл." : "Связать")
                                    active: modelData.connected
                                    onClicked: modelData.connected ? BluetoothControl.disconnectDevice(modelData.path)
                                                                   : BluetoothControl.connectDevice(modelData.path)
                                }
                                FlatBtn {
                                    id: btRmBtn
                                    visible: modelData.paired
                                    anchors.verticalCenter: parent.verticalCenter
                                    height: Math.round(26 * popover.uiScale)
                                    label: "✕"
                                    onClicked: BluetoothControl.removeDevice(modelData.path)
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
                                font.pixelSize: Math.round(12 * popover.uiScale)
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
                            font.pixelSize: Math.round(14 * popover.uiScale)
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
                                font.pixelSize: Math.round(11 * popover.uiScale)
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
                                    font.pixelSize: Math.round(12 * popover.uiScale)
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
                            font.pixelSize: Math.round(12 * popover.uiScale)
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
                        font.pixelSize: Math.round(12 * popover.uiScale)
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
                                    font.pixelSize: Math.round(12 * popover.uiScale)
                                    elide: Text.ElideRight
                                }
                                Text {
                                    visible: (modelData.body || "") !== ""
                                    width: parent.width
                                    text: modelData.body || ""
                                    color: Theme.dim
                                    font.family: Theme.font
                                    font.pixelSize: Math.round(11 * popover.uiScale)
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
