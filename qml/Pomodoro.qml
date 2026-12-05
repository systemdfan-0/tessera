pragma Singleton
import QtQuick
import Tessera.Core

// Помидор: 25 минут работы, 5 отдыха, после четвёртого — 15. Время считаем по часам, а не по тикам.
QtObject {
    id: p
    readonly property int workMin: Store.settings.pomodoroWork || 25
    readonly property int breakMin: Store.settings.pomodoroBreak || 5
    readonly property int longMin: 15
    property string phase: "work"      // work | break | long
    property bool running: false
    property int done: 0               // законченных рабочих отрезков
    property real endsAt: 0            // мс, когда закончится текущий отрезок (если идёт)
    property int left: workMin * 60    // секунд осталось
    readonly property int total: (phase === "work" ? workMin : phase === "long" ? longMin : breakMin) * 60
    readonly property real progress: total > 0 ? 1 - left / total : 0
    signal finished(string phase)

    function toggle() {
        if (running) { left = Math.max(0, Math.round((endsAt - Date.now()) / 1000)); running = false }
        else { endsAt = Date.now() + left * 1000; running = true }
    }
    function reset() { running = false; phase = "work"; done = 0; left = workMin * 60 }
    function next() {
        const was = phase
        if (phase === "work") { done++; phase = done % 4 === 0 ? "long" : "break" }
        else phase = "work"
        left = total
        endsAt = Date.now() + left * 1000
        finished(was)
    }
    onWorkMinChanged: if (!running && phase === "work") left = workMin * 60

    property Timer tick: Timer {
        interval: 250; repeat: true; running: p.running
        onTriggered: {
            p.left = Math.max(0, Math.ceil((p.endsAt - Date.now()) / 1000))
            if (p.left === 0) p.next()
        }
    }
    function text() { return Math.floor(left / 60) + ":" + String(left % 60).padStart(2, "0") }
}
