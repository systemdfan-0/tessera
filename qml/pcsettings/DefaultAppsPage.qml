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
        width: Math.min(page.width - 96 * page.uiScale, 880 * page.uiScale)
        spacing: 0

        Text {
            width: body.width
            topPadding: 18 * page.uiScale
            wrapMode: Text.WordWrap
            text: "Выбор записывается через xdg-mime для текущего пользователя. Список содержит приложения, которые объявляют поддержку нужного типа файлов."
            color: Theme.dim
            font.family: Theme.font
            font.pixelSize: 14 * page.uiScale
        }

        Heading { uiScale: page.uiScale; text: "Типы файлов" }
        SettingsCard {
            uiScale: page.uiScale
            Repeater {
                model: DefaultApps.categories()
                delegate: SettingRow {
                    id: catRow
                    required property string modelData
                    uiScale: page.uiScale
                    title: page.labelFor(catRow.modelData)
                    description: {
                        page.revision
                        const list = DefaultApps.handlers(catRow.modelData)
                        return list.length === 0
                            ? "Нет приложений для этого типа"
                            : "Сейчас: " + page.currentName(catRow.modelData)
                    }
                    Dropdown {
                        uiScale: page.uiScale
                        options: {
                            page.revision
                            const list = DefaultApps.handlers(catRow.modelData)
                            if (list.length === 0) return [{ id: "__none", name: "Не выбрано" }]
                            return [{ id: "__none", name: "Не выбрано" }].concat(
                                list.map(app => ({ id: app.appId, name: app.name })))
                        }
                        value: { page.revision; return DefaultApps.current(catRow.modelData) || "__none" }
                        onPicked: (id) => { if (id !== "__none") DefaultApps.set(catRow.modelData, id) }
                    }
                }
            }
        }

        Item {
            width: body.width
            height: 68 * page.uiScale
            MetroButton {
                anchors.top: parent.top
                anchors.topMargin: 20 * page.uiScale
                uiScale: page.uiScale
                text: "Обновить список"
                onClicked: { DefaultApps.refresh(); page.revision++ }
            }
        }
    }
}
