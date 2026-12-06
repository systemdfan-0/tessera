import QtQuick
import Tessera
import Tessera.Core

// Живая плитка «Часы»: время, дата, а при «подглядывании» — неделя или месяц
Item {
    id: t
    property var tile: ({})
    property real uiScale: 1
    property bool live: true
    property date now: new Date()
    property bool peek: false
    readonly property bool big: tile.size === "large"
    readonly property bool medium: tile.size === "medium"
    clip: true

    Timer { interval: 1000; running: true; repeat: true; triggeredOnStart: true; onTriggered: t.now = new Date() }
    Timer { interval: 7000; running: t.live && !t.big; repeat: true; onTriggered: t.peek = !t.peek }

    readonly property var days: ["воскресенье", "понедельник", "вторник", "среда", "четверг", "пятница", "суббота"]
    readonly property var months: ["января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа", "сентября", "октября", "ноября", "декабря"]
    readonly property var monthsNom: ["Январь", "Февраль", "Март", "Апрель", "Май", "Июнь", "Июль", "Август", "Сентябрь", "Октябрь", "Ноябрь", "Декабрь"]
    function two(n) { return n < 10 ? "0" + n : "" + n }

    // Лента, которая уезжает вверх: первое лицо — время, второе — календарь
    Item {
        id: strip
        width: t.width
        height: t.height * 2
        y: t.peek ? -t.height : 0
        Behavior on y { NumberAnimation { duration: 700; easing.type: Easing.OutQuint } }

        Item {
            width: t.width; height: t.height
            Text {
                id: time
                x: 14 * t.uiScale
                y: t.big ? 18 * t.uiScale : (t.medium ? 10 * t.uiScale : 6 * t.uiScale)
                text: t.now.getHours() + ":" + t.two(t.now.getMinutes())
                color: Theme.fg
                font.family: Theme.font
                font.weight: Font.Light
                font.pixelSize: (t.big ? 92 : t.medium ? 46 : 64) * t.uiScale
            }
            Text {
                x: 16 * t.uiScale
                anchors.top: time.bottom
                anchors.topMargin: -4 * t.uiScale
                width: t.width - 30 * t.uiScale
                text: t.days[t.now.getDay()] + (t.medium ? "" : ",\n" + t.now.getDate() + " " + t.months[t.now.getMonth()])
                color: Theme.fg
                font.family: Theme.font
                font.pixelSize: (t.big ? 22 : 18) * t.uiScale
                lineHeight: 1.05
                wrapMode: Text.WordWrap
            }
            // крупная плитка: месяц сразу под временем
            Grid {
                visible: t.big
                anchors.left: parent.left; anchors.leftMargin: 16 * t.uiScale
                anchors.bottom: parent.bottom; anchors.bottomMargin: 18 * t.uiScale
                columns: 7
                columnSpacing: 0
                Repeater {
                    model: 42
                    delegate: Text {
                        required property int index
                        readonly property date first: new Date(t.now.getFullYear(), t.now.getMonth(), 1)
                        readonly property int offset: (first.getDay() + 6) % 7
                        readonly property int day: index - offset + 1
                        readonly property int dim: new Date(t.now.getFullYear(), t.now.getMonth() + 1, 0).getDate()
                        width: (t.width - 32 * t.uiScale) / 7
                        height: 22 * t.uiScale
                        visible: index < Math.ceil((offset + dim) / 7) * 7
                        text: day >= 1 && day <= dim ? day : ""
                        color: day === t.now.getDate() ? Theme.fg : Qt.rgba(1, 1, 1, 0.66)
                        font.family: Theme.font
                        font.weight: day === t.now.getDate() ? Font.DemiBold : Font.Normal
                        font.pixelSize: 15 * t.uiScale
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }

        // второе лицо: неделя
        Item {
            y: t.height
            width: t.width; height: t.height
            Text {
                x: 14 * t.uiScale; y: 10 * t.uiScale
                text: t.monthsNom[t.now.getMonth()] + " " + t.now.getFullYear()
                color: Theme.fg
                font.family: Theme.font
                font.pixelSize: 18 * t.uiScale
            }
            Row {
                x: 12 * t.uiScale
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 30 * t.uiScale
                Repeater {
                    model: t.medium ? 4 : 7
                    delegate: Column {
                        required property int index
                        readonly property int shiftDays: t.medium ? index - 1 : index - ((t.now.getDay() + 6) % 7)
                        readonly property date d: new Date(t.now.getFullYear(), t.now.getMonth(), t.now.getDate() + shiftDays)
                        readonly property bool today: shiftDays === 0
                        width: (t.width - 24 * t.uiScale) / (t.medium ? 4 : 7)
                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: ["вс", "пн", "вт", "ср", "чт", "пт", "сб"][parent.d.getDay()]
                            color: Qt.rgba(1, 1, 1, parent.today ? 1 : 0.6)
                            font.family: Theme.font; font.pixelSize: 14 * t.uiScale
                        }
                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: parent.d.getDate()
                            color: Theme.fg
                            font.family: Theme.font
                            font.weight: parent.today ? Font.DemiBold : Font.Light
                            font.pixelSize: 26 * t.uiScale
                        }
                        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: parent.width * 0.5; height: 2 * t.uiScale; color: Theme.fg; visible: parent.today }
                    }
                }
            }
        }
    }
    Text {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: 9 * t.uiScale; anchors.bottomMargin: 7 * t.uiScale
        visible: !t.big
        text: "Календарь"
        color: Theme.fg
        font.family: Theme.font
        font.pixelSize: 15 * t.uiScale
        opacity: t.peek ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 300 } }
    }
}
