import QtQuick
import QtQuick.Window
import Tessera
import Tessera.Core
import "controls"

// Всплывающее уведомление в стиле Windows 8: справа сверху, акцентная полоса,
// иконка, заголовок, текст, кнопки действий, автоскрытие через 6 с.
// Клик по тосту выполняет действие по умолчанию; если его нет, но есть
// действие «open» (съёмный диск), выполняется оно.
Window {
    id: toastWin
    property real uiScale: 1
    // Для офскрин-превью можно передать тестовый объект, иначе берём из Notifications
    property var previewToast: null

    readonly property var toast: previewToast !== null ? previewToast : Notifications.currentToast
    readonly property bool hasToast: !!toast && (toast.id || 0) > 0
    readonly property var actionItems: (toast && toast.actions) ? toast.actions : []
    readonly property string clickActionKey: {
        if (!toast) return "default"
        if (toast.hasDefaultAction) return "default"
        for (let i = 0; i < actionItems.length; ++i) {
            if (String(actionItems[i].key || "") === "open") return "open"
        }
        return "default"
    }
    readonly property string iconSource: {
        if (!toast || !toast.appIcon) return ""
        const ic = String(toast.appIcon)
        if (ic.startsWith("file://")) return ic
        if (ic.startsWith("/")) return "file://" + ic
        return Theme.iconUrl(ic)
    }

    width: Math.round(380 * uiScale)
    height: Math.max(Math.round(88 * uiScale), cardContent.implicitHeight + Math.round(28 * uiScale))
    x: Math.round((Screen.desktopAvailableWidth || 1280) - width - 24 * uiScale)
    y: Math.round(24 * uiScale)
    visible: hasToast
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus | Qt.Tool

    Component.onCompleted: Notifications.configureToastWindow(toastWin)

    onToastChanged: {
        if (hasToast) {
            card.x = toastWin.width
            slideIn.restart()
            if (!toastWin.toast || toastWin.toast.timeoutMs !== 0)
                expireTimer.restart()
        } else {
            expireTimer.stop()
        }
    }

    Timer {
        id: expireTimer
        interval: (toastWin.toast && toastWin.toast.timeoutMs > 0) ? toastWin.toast.timeoutMs : 6000
        repeat: false
        running: toastWin.hasToast && toastWin.previewToast === null && (!toastWin.toast || toastWin.toast.timeoutMs !== 0) && !hoverArea.containsMouse
        onTriggered: {
            if (toastWin.hasToast) Notifications.expireToast(toastWin.toast.id)
        }
    }

    Rectangle {
        id: card
        width: toastWin.width
        height: toastWin.height
        color: Theme.surface
        border.width: 1
        border.color: Theme.line

        NumberAnimation {
            id: slideIn
            target: card
            property: "x"
            from: toastWin.width
            to: 0
            duration: 260
            easing.type: Easing.OutQuint
        }

        // Акцентная полоса слева в стиле Windows 8
        Rectangle {
            id: accentBar
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.max(4, Math.round(6 * toastWin.uiScale))
            color: Theme.accent
        }

        MouseArea {
            id: hoverArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if (toastWin.hasToast && toastWin.previewToast === null)
                    Notifications.invokeAction(toastWin.toast.id, toastWin.clickActionKey)
            }
        }

        Row {
            id: cardContent
            anchors.left: accentBar.right
            anchors.right: closeBtn.left
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Math.round(14 * toastWin.uiScale)
            anchors.rightMargin: Math.round(8 * toastWin.uiScale)
            spacing: Math.round(12 * toastWin.uiScale)

            // Иконка приложения
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(42 * toastWin.uiScale)
                height: width
                color: toastImg.status === Image.Ready ? "transparent" : Theme.accent

                Image {
                    id: toastImg
                    anchors.fill: parent
                    source: toastWin.iconSource
                    sourceSize: Qt.size(Math.round(64 * toastWin.uiScale), Math.round(64 * toastWin.uiScale))
                    smooth: true
                    mipmap: true
                    visible: status === Image.Ready
                }

                Text {
                    anchors.centerIn: parent
                    visible: toastImg.status !== Image.Ready
                    text: toastWin.toast && toastWin.toast.appName ? String(toastWin.toast.appName).charAt(0).toUpperCase() : "T"
                    color: "#FFFFFF"
                    font.family: Theme.font
                    font.weight: Font.DemiBold
                    font.pixelSize: Math.round(20 * toastWin.uiScale)
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(40, parent.width - Math.round(54 * toastWin.uiScale))
                spacing: Math.round(2 * toastWin.uiScale)

                Text {
                    width: parent.width
                    text: toastWin.toast ? (toastWin.toast.summary || toastWin.toast.appName || "Уведомление") : ""
                    color: Theme.fg
                    font.family: Theme.font
                    font.weight: Font.DemiBold
                    font.pixelSize: Math.round(17 * toastWin.uiScale)
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    visible: text !== ""
                    text: toastWin.toast ? (toastWin.toast.body || "") : ""
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: Math.round(15 * toastWin.uiScale)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    visible: !!(toastWin.toast && toastWin.toast.appName) && toastWin.toast.summary !== ""
                    text: toastWin.toast ? (toastWin.toast.appName || "") : ""
                    color: Qt.rgba(1, 1, 1, 0.45)
                    font.family: Theme.font
                    font.pixelSize: Math.round(13 * toastWin.uiScale)
                    elide: Text.ElideRight
                }

                // Действия уведомления (Desktop Notifications actions). Кнопки
                // универсальны: работают для дисков, мессенджеров и любых
                // приложений, которые передали actions в Notify().
                Flow {
                    width: parent.width
                    spacing: Math.round(8 * toastWin.uiScale)
                    visible: toastWin.actionItems.length > 0

                    Repeater {
                        model: toastWin.actionItems

                        delegate: MetroButton {
                            required property var modelData
                            uiScale: toastWin.uiScale
                            text: String(modelData.label || modelData.key || "")
                            onClicked: {
                                if (toastWin.previewToast === null && toastWin.hasToast && toastWin.toast)
                                    Notifications.invokeAction(toastWin.toast.id,
                                                               String(modelData.key || ""))
                            }
                        }
                    }
                }
            }
        }

        // Кнопка закрытия
        Item {
            id: closeBtn
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: Math.round(6 * toastWin.uiScale)
            width: Math.round(26 * toastWin.uiScale)
            height: width

            Rectangle {
                anchors.fill: parent
                color: closeArea.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
            }

            Text {
                anchors.centerIn: parent
                text: "×"
                color: closeArea.containsMouse ? Theme.fg : Theme.dim
                font.family: Theme.font
                font.pixelSize: Math.round(17 * toastWin.uiScale)
            }

            MouseArea {
                id: closeArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (toastWin.hasToast && toastWin.previewToast === null)
                        Notifications.dismiss(toastWin.toast.id)
                }
            }
        }
        Accessible.role: Accessible.AlertMessage
        Accessible.name: toastWin.toast ? ((toastWin.toast.summary || "") + " " + (toastWin.toast.body || "")) : "Уведомление"
    }
}
