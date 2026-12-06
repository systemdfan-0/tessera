import QtQuick
import Tessera
import Tessera.Core
import "controls"

// «Параметры» из Charms: громкость, яркость, Wi-Fi, Bluetooth и питание
Rectangle {
    id: qp
    property real uiScale: 1
    property bool open: false
    property string confirm: ""
    signal back()
    signal personalize()
    signal pcSettings()
    color: Theme.surface
    onOpenChanged: { QuickSettings.active = open; confirm = "" }

    MouseArea { anchors.fill: parent }
    // Внутренний край боковой панели — полоса акцента («Плитка и край»).
    Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: Theme.edgeLine; color: Theme.accent; z: 100 }

    // Строка уровня: подпись, кнопка mute (если нужна), ползунок и проценты.
    component LevelRow: Item {
        id: lv
        property real uiScale: qp.uiScale
        property string label
        property real value
        property bool muted: false
        property bool showMute: false
        signal moved(real v)
        signal muteToggled()

        width: parent ? parent.width : 300
        height: Math.round(78 * uiScale)

        Rectangle {
            visible: lv.y > 0
            width: parent.width; height: 1
            color: Theme.line
        }
        Text {
            x: Math.round(16 * lv.uiScale); y: Math.round(12 * lv.uiScale)
            text: lv.label
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Medium
            font.pixelSize: Math.round(15 * lv.uiScale)
        }
        Row {
            x: Math.round(16 * lv.uiScale)
            width: parent.width - Math.round(32 * lv.uiScale)
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Math.round(12 * lv.uiScale)
            spacing: Math.round(8 * lv.uiScale)
            MuteButton {
                id: mute
                visible: lv.showMute
                anchors.verticalCenter: parent.verticalCenter
                uiScale: lv.uiScale
                muted: lv.muted
                volume: lv.value
                onClicked: lv.muteToggled()
            }
            Slider {
                anchors.verticalCenter: parent.verticalCenter
                uiScale: lv.uiScale
                width: parent.width - (mute.visible ? mute.width + parent.spacing : 0) - pct.width - parent.spacing
                value: lv.value
                muted: lv.muted
                onMoved: (v) => lv.moved(v)
            }
            Text {
                id: pct
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(56 * lv.uiScale)
                horizontalAlignment: Text.AlignRight
                text: lv.muted ? "Без звука" : Math.round(lv.value * 100) + "%"
                color: Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(13 * lv.uiScale)
            }
        }
    }

    // Шапка в стиле остальных панелей: нейтральная поверхность, линия снизу.
    Rectangle {
        id: head
        width: parent.width
        height: Math.round(56 * qp.uiScale)
        color: Theme.surface
        GlyphButton {
            x: Math.round(12 * qp.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            uiScale: qp.uiScale
            glyph: "‹"
            accessibleName: "Назад"
            onClicked: qp.back()
        }
        Text {
            x: Math.round(58 * qp.uiScale)
            anchors.verticalCenter: parent.verticalCenter
            text: "Параметры"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Light
            font.pixelSize: Math.round(20 * qp.uiScale)
        }
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: 1
            color: Theme.line
        }
    }

    Flickable {
        id: scroller
        anchors.top: head.bottom
        anchors.bottom: powerRow.top
        anchors.left: parent.left
        anchors.right: parent.right
        contentWidth: width
        contentHeight: body.height + Math.round(24 * qp.uiScale)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            x: Math.round(16 * qp.uiScale)
            width: parent.width - Math.round(32 * qp.uiScale)
            topPadding: Math.round(4 * qp.uiScale)
            spacing: 0

            Heading { uiScale: qp.uiScale; text: "Звук" }
            SettingsCard {
                visible: QuickSettings.hasVolume
                uiScale: qp.uiScale
                LevelRow {
                    label: "Громкость"
                    value: QuickSettings.volume
                    muted: QuickSettings.muted
                    showMute: true
                    onMoved: (v) => QuickSettings.setVolume(v)
                    onMuteToggled: QuickSettings.toggleMute()
                }
            }
            SettingsCard {
                visible: !QuickSettings.hasVolume
                uiScale: qp.uiScale
                Item {
                    width: parent.width
                    height: Math.round(68 * qp.uiScale)
                    Text {
                        anchors.fill: parent
                        anchors.margins: Math.round(16 * qp.uiScale)
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap
                        text: "Звук недоступен: нет активного устройства вывода."
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * qp.uiScale)
                    }
                }
            }

            Heading { uiScale: qp.uiScale; text: "Экран" }
            SettingsCard {
                visible: QuickSettings.hasBrightness
                uiScale: qp.uiScale
                LevelRow {
                    label: "Яркость"
                    value: QuickSettings.brightness
                    onMoved: (v) => QuickSettings.setBrightness(v)
                }
            }
            SettingsCard {
                visible: !QuickSettings.hasBrightness
                uiScale: qp.uiScale
                Item {
                    width: parent.width
                    height: Math.round(68 * qp.uiScale)
                    Text {
                        anchors.fill: parent
                        anchors.margins: Math.round(16 * qp.uiScale)
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap
                        text: "Яркость недоступна на этом экране."
                        color: Theme.dim
                        font.family: Theme.font
                        font.pixelSize: Math.round(14 * qp.uiScale)
                    }
                }
            }

            Heading { visible: QuickSettings.hasWifi || QuickSettings.hasBluetooth; uiScale: qp.uiScale; text: "Сети" }
            SettingsCard {
                visible: QuickSettings.hasWifi || QuickSettings.hasBluetooth
                uiScale: qp.uiScale
                SettingRow {
                    visible: QuickSettings.hasWifi
                    uiScale: qp.uiScale
                    title: "Wi-Fi"
                    description: QuickSettings.wifi ? "Включён" : "Выключен"
                    Toggle {
                        uiScale: qp.uiScale
                        checked: QuickSettings.wifi
                        onToggled: (v) => QuickSettings.setWifi(v)
                    }
                }
                SettingRow {
                    visible: QuickSettings.hasBluetooth
                    uiScale: qp.uiScale
                    title: "Bluetooth"
                    description: QuickSettings.bluetooth ? "Включён" : "Выключен"
                    Toggle {
                        uiScale: qp.uiScale
                        checked: QuickSettings.bluetooth
                        onToggled: (v) => QuickSettings.setBluetooth(v)
                    }
                }
            }

            Heading { uiScale: qp.uiScale; text: "Быстро" }
            SettingsCard {
                uiScale: qp.uiScale
                SettingRow {
                    uiScale: qp.uiScale
                    title: "Звуки Пуска"
                    Toggle {
                        uiScale: qp.uiScale
                        checked: Store.settings.sounds !== false
                        onToggled: (v) => Store.set("sounds", v)
                    }
                }
                SettingRow {
                    uiScale: qp.uiScale
                    title: "Снег"
                    Toggle {
                        uiScale: qp.uiScale
                        checked: Theme.snow
                        onToggled: (v) => Store.set("snow", v ? "always" : "off")
                    }
                }
            }

            Heading { uiScale: qp.uiScale; text: "Ещё" }
            SettingsCard {
                uiScale: qp.uiScale
                SettingRow {
                    uiScale: qp.uiScale
                    title: "Персонализация"
                    description: "Акцент и обои"
                    MetroButton {
                        uiScale: qp.uiScale
                        text: "Открыть"
                        onClicked: qp.personalize()
                    }
                }
                SettingRow {
                    uiScale: qp.uiScale
                    title: "Параметры ПК"
                    description: "Все настройки системы"
                    MetroButton {
                        uiScale: qp.uiScale
                        text: "Открыть"
                        onClicked: qp.pcSettings()
                    }
                }
            }
        }
    }

    // питание: второй щелчок подтверждает
    Row {
        id: powerRow
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Math.round(16 * qp.uiScale)
        anchors.rightMargin: Math.round(16 * qp.uiScale)
        anchors.bottomMargin: Math.round(16 * qp.uiScale)
        spacing: Math.round(8 * qp.uiScale)
        Repeater {
            model: [{ id: "suspend", text: "Сон" }, { id: "reboot", text: "Перезагрузка" }, { id: "poweroff", text: "Выключение" }]
            delegate: MetroButton {
                required property var modelData
                readonly property bool asking: qp.confirm === modelData.id
                width: (powerRow.width - 2 * powerRow.spacing) / 3
                height: Math.round(40 * qp.uiScale)
                uiScale: qp.uiScale
                primary: asking
                text: asking ? "Точно?" : modelData.text
                onClicked: {
                    if (modelData.id === "suspend" || qp.confirm === modelData.id) {
                        qp.confirm = ""
                        Launcher.power(modelData.id)
                    } else {
                        qp.confirm = modelData.id
                    }
                }
            }
        }
    }
}
