import QtQuick
import Tessera
import Tessera.Core
import "../controls"

// Приложения по умолчанию: браузер, файловый менеджер, почта, медиа и текст.
Flickable {
    id: page
    property real uiScale: 1
    property int revision: 0
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: body.height + 60 * uiScale

    function labelFor(category) {
        const labels = {
            browser: "Браузер",
            filemanager: "Файловый менеджер",
            mail: "Почта",
            image: "Просмотр изображений",
            video: "Видеоплеер",
            music: "Аудиоплеер",
            text: "Текстовый редактор"
        }
        return labels[category] || category
    }
    function currentName(category) {
        revision // зависимость от сигнала changed()
        const id = DefaultApps.current(category)
        if (!id) return "Не выбрано"
        const app = Apps.get(id)
        return app.name || id
    }

    Connections {
        target: DefaultApps
        function onChanged() { page.revision++ }
    }

    Column {
        id: body
        x: 48 * page.uiScale
        width: Math.min(page.width - 96 * page.uiScale, 980 * page.uiScale)
        spacing: 0

        Text {
            width: body.width
            wrapMode: Text.WordWrap
            text: "Выбор записывается через xdg-mime для текущего пользователя. Список содержит приложения, которые объявляют поддержку нужного типа файлов."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 13 * page.uiScale
            bottomPadding: 4 * page.uiScale
        }

        Repeater {
            model: DefaultApps.categories()
            delegate: Column {
                id: catColumn
                required property string modelData
                width: body.width
                spacing: 6 * page.uiScale

                Heading { text: page.labelFor(catColumn.modelData) }
                Text {
                    text: "Сейчас: " + page.currentName(catColumn.modelData)
                    color: Theme.accent
                    font.family: Theme.font
                    font.pixelSize: 13 * page.uiScale
                }
                Flow {
                    id: appsFlow
                    property string category: catColumn.modelData
                    width: body.width
                    spacing: 6 * page.uiScale
                    Repeater {
                        model: DefaultApps.handlers(appsFlow.category)
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool on: DefaultApps.current(appsFlow.category) === modelData.appId
                            width: Math.max(150 * page.uiScale, appText.implicitWidth + 24 * page.uiScale)
                            height: 38 * page.uiScale
                            color: on ? Theme.accent : "transparent"
                            border.width: on ? 0 : 1
                            border.color: Theme.faint
                            Text {
                                id: appText
                                anchors.centerIn: parent
                                text: modelData.name
                                color: Theme.fg
                                font.family: Theme.font
                                font.pixelSize: 13 * page.uiScale
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: DefaultApps.set(appsFlow.category, modelData.appId)
                            }
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: modelData.name
                            Accessible.checked: on
                        }
                    }
                }
                Text {
                    visible: DefaultApps.handlers(catColumn.modelData).length === 0
                    text: "Нет приложений для этого типа"
                    color: Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 12 * page.uiScale
                }
            }
        }

        MetroButton {
            uiScale: page.uiScale
            text: "Обновить список"
            onClicked: { DefaultApps.refresh(); page.revision++ }
        }
    }
}
