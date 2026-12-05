import QtQuick
import QtMultimedia
import Tessera
import Tessera.Core

// Звуки интерфейса: короткие «стеклянные» сигналы, синтезированы tools/make-sounds.py
QtObject {
    id: snd
    readonly property bool on: Store.settings.sounds !== false
    readonly property real volume: Store.settings.soundVolume !== undefined ? Store.settings.soundVolume : 0.5

    function fx(name) { return Qt.createQmlObject("import QtMultimedia; SoundEffect { source: 'qrc:/qt/qml/Tessera/data/sounds/" + name + ".wav' }", snd) }
    readonly property var effects: ({
        "start-open": fx("start-open"), "launch": fx("launch"), "click": fx("click"), "apps": fx("apps"), "edit": fx("edit")
    })

    // Послушать из настроек — играет даже при выключенных звуках
    function preview(name) {
        const e = effects[name]
        if (!e) return
        e.volume = Math.max(0.2, volume)
        e.play()
    }

    function play(name) {
        if (!on || volume <= 0) return
        const e = effects[name]
        if (!e) return
        e.volume = volume
        e.play()
    }
}
