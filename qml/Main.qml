import QtQuick
import QtQml
import QtQuick.Window
import QtQuick.Dialogs
import Tessera
import Tessera.Core
import "Pack.js" as Pack

Window {
    id: win
    width: 1600
    height: 900
    visible: true
    title: "Tessera"
    color: Theme.bg
    flags: Shell.windowed ? Qt.Window : (Qt.Window | Qt.FramelessWindowHint)
    visibility: Shell.windowed ? Window.Windowed : Window.FullScreen

    // start | apps
    property string view: Shell.startView === "apps" ? "apps" : "start"
    property bool editing: Shell.startView === "edit"
    property string selectedKey: ""
    property string selectedApp: ""
    // Плитка, для которой открыт выбор фото: пока диалог открыт, выделение может смениться.
    property string photoPickKey: ""
    property bool settingsOpen: Shell.startView === "settings"
    property bool pcSettingsOpen: false
    property string pcSettingsCategory: "personalization"
    property string pcSettingsReveal: ""
    property var groups: []
    // Масштаб интерфейса: логическая плотность экрана (масштаб вывода уже учтён
    // Qt) и высота окна; Store.settings.uiScale — ручной выбор в «Экране».
    readonly property real scale: Shell.uiScale(Screen.pixelDensity * 25.4, height, Store.settings.uiScale || "auto")

    Behavior on color { ColorAnimation { duration: 400 } }
    onViewChanged: if (view === "apps") sounds.play("apps")
    onEditingChanged: if (editing) sounds.play("edit")
    Sounds { id: sounds }
    // «Пуск под музыку»: слушаем, что играет в колонках, только пока Пуск на экране и музыка играет
    Binding {
        target: AudioLevel; property: "active"
        value: Theme.musicPulse && AudioLevel.available && win.visible && win.view === "start" && !win.editing && !win.launching && !win.retro && Media.playing
    }
    Connections { target: AudioLevel; function onBeat() { startView.beat() } }
    Connections { target: Pomodoro; function onFinished(phase) { sounds.preview(phase === "work" ? "start-open" : "edit") } }

    // ---------- данные ----------
    function makeDefaultLayout() {
        const g1 = [{ key: Pack.uid(), type: "clock", size: "wide" }, { key: Pack.uid(), type: "photos", size: "large" },
                    { key: Pack.uid(), type: "music", size: "wide" }, { key: Pack.uid(), type: "system", size: "medium" },
                    { key: Pack.uid(), type: "folder", folder: "downloads", size: "medium" }]
        const picks = [
            ["firefox", "org.mozilla.firefox", "chromium", "google-chrome", "brave-browser", "zen", "vivaldi-stable", "org.gnome.Epiphany"],
            ["org.kde.dolphin", "thunar", "pcmanfm", "pcmanfm-qt", "nemo", "org.gnome.Nautilus"],
            ["kitty", "Alacritty", "foot", "org.kde.konsole", "org.gnome.Console", "org.gnome.Ptyxis", "org.gnome.Terminal"],
            ["systemsettings", "org.kde.systemsettings", "org.gnome.Settings", "gnome-control-center"],
            ["org.telegram.desktop", "telegramdesktop", "discord", "vesktop"],
            ["code", "code-oss", "visual-studio-code", "codium", "dev.zed.Zed", "org.kde.kate", "org.gnome.TextEditor"],
            ["steam", "com.valvesoftware.Steam", "lutris"],
            ["org.kde.kcalc", "qalculate-gtk", "org.gnome.Calculator"],
            ["octopi", "org.kde.discover", "org.gnome.Software"],
            ["spotify", "com.spotify.Client", "elisa", "org.gnome.Music", "rhythmbox"],
            ["blender", "org.blender.Blender", "org.kde.krita", "gimp", "org.gimp.GIMP", "inkscape"],
            ["obs", "com.obsproject.Studio", "vlc", "mpv", "org.gnome.Totem"]
        ]
        const sizes = ["wide", "medium", "medium", "small", "medium", "medium", "wide", "small", "small", "medium", "medium", "medium"]
        const g2 = []
        for (let i = 0; i < picks.length; i++) {
            const id = Apps.firstOf(picks[i])
            if (id) g2.push({ key: Pack.uid(), type: "app", appId: id, size: sizes[i] })
        }
        // Если набор маленький — добавим что найдётся, но без служебных ярлыков:
        // клиент/сервер уже закреплённой программы (footclient, foot-server),
        // её дополнения (thunar-bulk-rename), тестовые утилиты и системные панели.
        if (g2.length < 6) {
            const more = Apps.all()
            for (let k = 0; k < more.length && g2.length < 8; k++)
                if (isPinFiller(more[k], g2)) g2.push({ key: Pack.uid(), type: "app", appId: more[k].appId, size: "medium" })
        }
        return [{ title: "Главное", tiles: g1 }, { title: "Приложения", tiles: g2 }]
    }
    function isPinFiller(app, pinned) {
        const id = String(app.appId).toLowerCase()
        if (pinned.some(t => { const p = String(t.appId).toLowerCase(); return id === p || id.startsWith(p) || p.startsWith(id) }))
            return false
        if (/test|server|daemon|helper|finder|qv4l2|qvidcap|bulk.?rename/i.test(id + " " + app.name)) return false
        const cats = app.categories || []
        return !cats.some(c => /^(System|Settings|Development|Monitor|PackageManager|TerminalEmulator)$/i.test(c))
    }
    function loadGroups() {
        let g = Store.groups
        if (!g || g.length === 0) g = makeDefaultLayout()
        // убираем плитки удалённых приложений
        for (const grp of g) {
            for (const t of grp.tiles) if (t.type === "stack") t.tiles = (t.tiles || []).filter(x => Apps.has(x.appId))
            grp.tiles = grp.tiles.filter(t => (t.type !== "app" || Apps.has(t.appId)) && (t.type !== "stack" || t.tiles.length > 0))
        }
        groups = g.filter(grp => grp.tiles.length > 0)
    }
    function commit(g) {
        groups = g.filter(grp => grp.tiles.length > 0)
        Store.setGroups(groups)
    }
    function clone() { return JSON.parse(JSON.stringify(groups)) }
    function findTile(key) {
        for (let gi = 0; gi < groups.length; gi++)
            for (let ti = 0; ti < groups[gi].tiles.length; ti++)
                if (groups[gi].tiles[ti].key === key) return { g: gi, t: ti, tile: groups[gi].tiles[ti] }
        return null
    }
    function isPinned(appId) {
        for (const grp of groups) for (const t of grp.tiles) {
            if (t.type === "app" && t.appId === appId) return true
            if (t.type === "stack" && (t.tiles || []).some(x => x.appId === appId)) return true
        }
        return false
    }
    function pin(appId) {
        if (isPinned(appId)) return
        const g = clone()
        if (g.length === 0) g.push({ title: "", tiles: [] })
        g[g.length - 1].tiles.push({ key: Pack.uid(), type: "app", appId: appId, size: "medium" })
        commit(g)
    }
    function unpinApp(appId) {
        const g = clone()
        for (const grp of g) {
            for (const t of grp.tiles) if (t.type === "stack") t.tiles = t.tiles.filter(x => x.appId !== appId)
            grp.tiles = grp.tiles.filter(t => !(t.type === "app" && t.appId === appId) && !(t.type === "stack" && t.tiles.length === 0))
        }
        commit(g)
    }
    function unpin(key) {
        const g = clone()
        for (const grp of g) grp.tiles = grp.tiles.filter(t => t.key !== key)
        selectedKey = ""
        commit(g)
    }
    function resize(key, size) {
        const g = clone(), f = findTile(key)
        if (!f) return
        g[f.g].tiles[f.t].size = size
        commit(g)
    }
    function toggleLive(key) {
        const g = clone(), f = findTile(key)
        if (!f) return
        g[f.g].tiles[f.t].still = !g[f.g].tiles[f.t].still
        commit(g)
    }
    // Выбранные фото хранятся в самой плитке (массив file://-URL); пусто —
    // обычный показ свежих снимков из «Изображений».
    function setPhotos(key, urls) {
        const g = clone(), f = findTile(key)
        if (!f) return
        const list = (urls || []).filter(u => !!u)
        if (list.length > 0) g[f.g].tiles[f.t].photos = list
        else delete g[f.g].tiles[f.t].photos
        commit(g)
    }
    function pickPhotos() {
        photoPickKey = selectedKey
        photoPicker.open()
    }
    // Свойство плитки из боковой панели «Плитка»: применяется сразу и сохраняется.
    function setTileField(key, field, value) {
        const g = clone(), f = findTile(key)
        if (!f) return
        const t = g[f.g].tiles[f.t]
        const optional = field === "color" || field === "icon" || field === "image" || field === "title"
        if (optional && (value === "" || value === null || value === undefined)) delete t[field]
        else t[field] = value
        commit(g)
    }
    function openTileEditor(key) {
        const f = findTile(key)
        if (!f) return
        tileEditor.load(f.tile, key)
        tileEditor.open = true
        tileEditor.forceActiveFocus()
    }
    // «Своя плитка…»: ссылка, файл/папка или команда. Ничего не запускается.
    function addCustomTile() {
        const g = clone()
        if (g.length === 0) g.push({ title: "", tiles: [] })
        const t = { key: Pack.uid(), type: "custom", size: "medium", title: "",
                    action: "url", target: "", terminal: false, icon: "", color: "", image: "" }
        g[0].tiles.push(t)
        commit(g)
        selectedKey = t.key
        openTileEditor(t.key)
    }
    function move(key, toGroup, toIndex) {
        const g = clone(), f = findTile(key)
        if (!f) return
        const tile = g[f.g].tiles.splice(f.t, 1)[0]
        if (toGroup >= g.length) { g.push({ title: "", tiles: [tile] }) }
        else {
            if (toGroup === f.g && toIndex > f.t) toIndex--
            g[toGroup].tiles.splice(Math.max(0, Math.min(toIndex, g[toGroup].tiles.length)), 0, tile)
        }
        commit(g)
    }
    // ---------- папки ----------
    function merge(key, targetKey) {
        const g = clone(), a = findTile(key), b = findTile(targetKey)
        if (!a || !b || key === targetKey) return
        const dragged = g[a.g].tiles[a.t]
        const target = g[b.g].tiles[b.t]
        const item = { key: dragged.key, type: "app", appId: dragged.appId, size: "medium" }
        if (target.type === "stack") target.tiles.push(item)
        else g[b.g].tiles[b.t] = { key: Pack.uid(), type: "stack", title: "", size: target.size === "wide" ? "wide" : "medium",
                                   tiles: [{ key: target.key, type: "app", appId: target.appId, size: "medium" }, item] }
        g[a.g].tiles.splice(g[a.g].tiles.indexOf(dragged), 1)
        commit(g)
    }
    function takeOut(stackKey, tileKey) {
        const g = clone(), f = findTile(stackKey)
        if (!f) return
        const st = g[f.g].tiles[f.t]
        const idx = st.tiles.findIndex(x => x.key === tileKey)
        if (idx < 0) return
        const item = st.tiles.splice(idx, 1)[0]
        g[f.g].tiles.splice(f.t + 1, 0, item)
        if (st.tiles.length === 1) { g[f.g].tiles[f.t] = st.tiles[0]; stackPanel.close() }
        commit(g)
        if (stackPanel.shown) { const n = findTile(stackKey); if (n) stackPanel.stack = n.tile }
    }
    function ungroup(stackKey) {
        const g = clone(), f = findTile(stackKey)
        if (!f) return
        const st = g[f.g].tiles[f.t]
        g[f.g].tiles.splice(f.t, 1, ...st.tiles)
        selectedKey = ""
        commit(g)
    }
    function renameStack(stackKey, title) {
        const g = clone(), f = findTile(stackKey)
        if (!f) return
        g[f.g].tiles[f.t].title = title
        commit(g)
    }

    function renameGroup(gi, title) {
        const g = clone()
        if (!g[gi]) return
        g[gi].title = title
        commit(g)
    }
    // ---------- встроенные плитки ----------
    readonly property var builtinTiles: [
        { type: "clock", name: "Часы", size: "wide" },
        { type: "photos", name: "Фотографии", size: "large" },
        { type: "music", name: "Музыка", size: "wide" },
        { type: "system", name: "Система", size: "medium" },
        { type: "folder", folder: "downloads", name: "Загрузки", size: "medium" },
        { type: "updates", name: "Обновления системы", size: "medium" },
        { type: "notifications", name: "Уведомления", size: "wide" },
        { type: "weather", name: "Погода", size: "wide" },
        { type: "pomodoro", name: "Помидор", size: "medium" }
    ]
    function hasBuiltin(b) {
        for (const grp of groups) for (const t of grp.tiles)
            if (t.type === b.type && (b.type !== "folder" || t.folder === b.folder)) return true
        return false
    }
    function addBuiltin(type, folder) {
        const b = builtinTiles.find(x => x.type === type && (type !== "folder" || x.folder === folder))
        if (!b || hasBuiltin(b)) return
        const g = clone()
        if (g.length === 0) g.push({ title: "", tiles: [] })
        const t = { key: Pack.uid(), type: b.type, size: b.size }
        if (b.folder) t.folder = b.folder
        g[0].tiles.push(t)
        commit(g)
        selectedKey = t.key
    }

    function resetLayout() { commit(makeDefaultLayout()) }

    function openPcSettings(category, reveal) {
        const cat = category || "personalization"
        pcSettingsCategory = cat
        pcSettingsReveal = reveal || ""
        pcSettingsOpen = true
        win.showShell()
        pcSettingsView.forceActiveFocus()
    }
    function closePcSettings() {
        pcSettingsOpen = false
        pcSettingsReveal = ""
        rootFocus.forceActiveFocus()
    }
    function openNotificationCenter() {
        notificationCenter.open()
    }
    Component.onCompleted: {
        loadGroups()
        if (Store.firstRun) Store.setGroups(groups)
        startView.enter()
        if (Toplevels.inTesseraSession) themeSyncTimer.restart()
        if (Shell.startView === "hidden") hideShellImmediate()
        else if (Shell.startView === "glance") glance.open()
        else if (Shell.startView === "switcher") switcher.open()
        else if (Shell.startView === "clipboard") clipboardPanel.open()
        else if (Shell.startView === "notifications" && !Shell.windowed) notificationCenter.open()
        else if (Shell.startView === "quick") { charms.open(); charms.panel = true }
        else if (Shell.startView === "pcsettings" || Shell.startView.startsWith("pcsettings:")) {
            const c = Shell.startView.indexOf(":") >= 0 ? Shell.startView.substring(Shell.startView.indexOf(":") + 1) : "personalization"
            openPcSettings(c, "")
        }
    }
    Timer {
        id: themeSyncTimer
        interval: 150
        repeat: false
        onTriggered: {
            ThemeSync.sync(Theme.appThemeSync, Theme.accent, Theme.bg, InputSettings.cursorTheme, InputSettings.cursorSize)
            InputSettings.syncWayfireDecor(Theme.accent)
        }
    }
    Connections {
        target: Theme
        function onAccentChanged() { if (Toplevels.inTesseraSession) themeSyncTimer.restart() }
        function onBgChanged() { if (Toplevels.inTesseraSession) themeSyncTimer.restart() }
        function onAppThemeSyncChanged() { if (Toplevels.inTesseraSession) themeSyncTimer.restart() }
    }
    Connections {
        target: InputSettings
        function onChanged() { if (Toplevels.inTesseraSession) themeSyncTimer.restart() }
    }
    Connections {
        target: Apps
        function onReloaded() { win.loadGroups() }
    }

    // ---------- показать / спрятать ----------
    property bool launching: false
    property bool hiding: false
    ParallelAnimation {
        id: openAnim
        NumberAnimation { target: rootFocus; property: "scale"; to: 1.0; duration: 280; easing.type: Theme.easeOut }
        NumberAnimation { target: rootFocus; property: "opacity"; to: 1.0; duration: 220; easing.type: Theme.easeOut }
        NumberAnimation { target: wallpaperLayer; property: "opacity"; to: 1.0; duration: 220; easing.type: Theme.easeOut }
    }
    ParallelAnimation {
        id: closeAnim
        NumberAnimation { target: rootFocus; property: "scale"; to: 0.96; duration: 180; easing.type: Theme.easeIn }
        NumberAnimation { target: rootFocus; property: "opacity"; to: 0.0; duration: 180; easing.type: Theme.easeIn }
        NumberAnimation { target: wallpaperLayer; property: "opacity"; to: 0.0; duration: 180; easing.type: Theme.easeIn }
        onFinished: {
            win.hiding = false
            win.visible = false
            rootFocus.scale = 1.0
            rootFocus.opacity = 1.0
            wallpaperLayer.opacity = 1.0
            win.view = "start"
            appsView.clear()
        }
    }
    function showShell() {
        closeAnim.stop()
        hiding = false
        splash.reset(); launching = false
        if (!win.visible) {
            sounds.play("start-open")
            rootFocus.scale = 0.94
            rootFocus.opacity = 0.0
            wallpaperLayer.opacity = 0.0
            win.visible = true
            view = "start"
            startView.enter()
            openAnim.restart()
        } else if (rootFocus.opacity < 1.0) {
            openAnim.restart()
        }
        win.raise()
        win.requestActivate()
        rootFocus.forceActiveFocus()
    }
    function resetTransientPopups() {
        editing = false; selectedKey = ""; selectedApp = ""; settingsOpen = false; pcSettingsOpen = false; pcSettingsReveal = ""; stackPanel.stack = null; bgMenu.close(); charms.close(); switcher.close(); clipboardPanel.close(); notificationCenter.close(); tileEditor.open = false
    }
    function hideShellImmediate() {
        closeAnim.stop()
        hiding = false
        resetTransientPopups()
        if (Shell.windowed) { view = "start"; startView.enter(); return }
        win.visible = false
        rootFocus.scale = 1.0
        rootFocus.opacity = 1.0
        wallpaperLayer.opacity = 1.0
        view = "start"
        appsView.clear()
    }
    function hideShell() {
        resetTransientPopups()
        if (Shell.windowed) { view = "start"; startView.enter(); return }
        if (win.visible && !win.hiding) {
            win.hiding = true
            openAnim.stop()
            closeAnim.restart()
        }
    }
    Connections {
        target: Shell
        function onToggleRequested() { if (win.visible && win.active) win.hideShell(); else win.showShell() }
        function onShowRequested() { win.showShell() }
        function onHideRequested() { win.hideShell() }
        function onSettingsRequested() { win.showShell(); win.settingsOpen = true }
        function onPcSettingsRequested(category) { win.openPcSettings(category, "") }
        function onGlanceRequested() { win.showShell(); glance.open() }
        function onSwitcherRequested() { win.showShell(); switcher.open() }
        function onSearchRequested() { win.showShell(); win.view = "apps"; appsView.startSearch("") }
        function onCharmsRequested() { win.showShell(); charms.open() }
        function onClipboardRequested() { clipboardPanel.toggle() }
        function onNotificationsRequested() { notificationCenter.toggle() }
        function onWallpaperRequested(path) { Theme.useImage(path); win.showShell() }
        // Клавиши мультимедиа: значение меняет QuickSettings, OSD показывает
        // отдельное overlay-окно. Пуск при этом не открывается и не прячется.
        function onVolumeUpRequested() { QuickSettings.stepVolume(0.05) }
        function onVolumeDownRequested() { QuickSettings.stepVolume(-0.05) }
        function onMuteRequested() { QuickSettings.toggleMuteCommand() }
        function onMicMuteRequested() { QuickSettings.toggleMicMuteCommand() }
        function onBrightnessUpRequested() { QuickSettings.stepBrightness(0.05) }
        function onBrightnessDownRequested() { QuickSettings.stepBrightness(-0.05) }
    }
    Connections {
        target: QuickSettings
        function onCommandApplied(kind) { osd.show(kind) }
    }
    // Запуск: плитка разворачивается на весь экран цветом приложения, как заставка в Windows 8
    function launchApp(appId, rect) {
        if (launching) return
        launching = true
        sounds.play("launch")
        const app = Apps.get(appId)
        Notifications.markAppRead(appId, app.name || "")
        splash.custom = false
        splash.appId = appId
        splash.color = Theme.tileColor({ type: "app", appId: appId })
        splash.icon = app.iconName || ""
        const r = rect || Qt.rect(win.width / 2 - 60 * scale, win.height / 2 - 60 * scale, 120 * scale, 120 * scale)
        splash.from = r
        startView.leave()
        splash.play()
    }
    // Плитка-ссылка/файл/команда: та же заставка, но по завершении — openPath/runCommand.
    function launchCustom(tile, rect) {
        if (launching) return
        const target = String(tile.target || "").trim()
        if (target === "") return
        launching = true
        sounds.play("launch")
        splash.custom = true
        splash.appId = ""
        splash.action = tile.action || "url"
        splash.target = target
        splash.terminal = tile.terminal === true
        splash.color = Theme.tileColor(tile)
        splash.icon = tile.icon || (tile.action === "path" ? "folder" : tile.action === "command" ? "utilities-terminal" : "web-browser")
        const r = rect || Qt.rect(win.width / 2 - 60 * scale, win.height / 2 - 60 * scale, 120 * scale, 120 * scale)
        splash.from = r
        startView.leave()
        splash.play()
    }
    function finishLaunch() {
        if (splash.custom) {
            if (splash.action === "command") Launcher.runCommand(splash.target, splash.terminal)
            else Launcher.openPath(splash.target)
        } else Launcher.launch(splash.appId)
        splash.waitingForWindow = true
        splashFallback.interval = splash.custom ? 420 : ((Toplevels.available && !Shell.windowed) ? 1500 : 260)
        splashFallback.restart()
    }
    function completeLaunch() {
        splashFallback.stop()
        splash.waitingForWindow = false
        launching = false
        if (Store.settings.hideAfterLaunch !== false && !Shell.windowed) splash.fadeOutAndHide()
        else { splash.fadeOut(); startView.enter() }
    }
    Connections {
        target: Toplevels
        function onToplevelAdded() {
            if (splash.waitingForWindow) win.completeLaunch()
        }
    }
    function openFolder(kind) { Launcher.openPath(Launcher.folder(kind)); if (Store.settings.hideAfterLaunch !== false) hideShell() }
    property alias startView: startView

    // ---------- сцена ----------
    HoverHandler {
        id: hoverPt
        property point last
        // pointChanged приходит и без движения — будим только при настоящем сдвиге курсора
        onPointChanged: {
            const p = point.position
            if (Math.abs(p.x - last.x) + Math.abs(p.y - last.y) > 2) { last = p; win.wake() }
        }
    }

    // Простой: 25 с без мыши и клавиатуры — плитки начинают переворачиваться волнами
    property bool idle: false
    Timer { id: idleTimer; interval: 25000; running: win.visible; onTriggered: { win.idle = true; startView.wave() } }
    Timer {
        interval: 9000; repeat: true
        running: win.idle && win.visible && win.view === "start" && !win.editing && !win.launching && !win.settingsOpen && !win.pcSettingsOpen && Store.settings.tileWall !== false
        onTriggered: startView.wave()
    }
    // ---------- пасхалка: ↑↑↓↓←→←→BA — ретро-режим ----------
    property bool retro: false
    property int konamiAt: 0
    readonly property var konamiSeq: [Qt.Key_Up, Qt.Key_Up, Qt.Key_Down, Qt.Key_Down, Qt.Key_Left, Qt.Key_Right, Qt.Key_Left, Qt.Key_Right, Qt.Key_B, Qt.Key_A]
    function konami(e) {
        if (e.key === konamiSeq[konamiAt]) {
            konamiAt++
            // без GPU шейдеры не работают — ретро-режим там недоступен
            if (konamiAt === konamiSeq.length) { konamiAt = 0; if (rootFocus.GraphicsInfo.api === GraphicsInfo.Software) return true; retro = !retro; sounds.preview(retro ? "start-open" : "apps") }
            return konamiAt > 8 || konamiAt === 0   // B и A не должны запускать поиск
        }
        konamiAt = e.key === konamiSeq[0] ? 1 : 0
        return false
    }
    function wake() { idle = false; idleTimer.restart(); glance.resetIdle() }
    // Слой обоев: из него же стеклянные плитки берут размытую подложку
    Item {
        id: wallpaperLayer
        anchors.fill: parent
        Rectangle { anchors.fill: parent; color: Theme.bg; visible: Theme.tileStyle === "glass" }
        Loader {
            anchors.fill: parent
            active: Theme.wallpaper !== "none"
            sourceComponent: Wallpaper {
                offset: startView.scrollX
                uiScale: win.scale
                pointer: hoverPt.point.position
                // Стеклянная плитка сама рисует блик под курсором; если оставить
                // ещё и подсветку обоев, она попадёт в размытую подложку плитки
                // и свет под курсором получится двойным.
                glowOn: hoverPt.hovered && !(Theme.tileStyle === "glass" && startView.hoveredTiles > 0)
                running: win.visible
            }
        }
        Backdrop { anchors.fill: parent; offset: startView.scrollX; visible: Theme.pattern && Theme.wallpaper === "none" }
    }
    // Один размытый источник на весь экран для всех стеклянных плиток
    GlassTile.Backdrop {
        id: glassBackdrop
        anchors.fill: wallpaperLayer
        source: wallpaperLayer
        active: Theme.tileStyle === "glass" && win.visible && wallpaperLayer.GraphicsInfo.api !== GraphicsInfo.Software
    }
    Loader {
        anchors.fill: parent
        active: Theme.snow
        sourceComponent: Snow { uiScale: win.scale; pointer: hoverPt.point.position; running: win.visible && !win.launching }
    }

    FocusScope {
        id: rootFocus
        anchors.fill: parent
        focus: true

        Keys.onPressed: (e) => {
            win.wake()
            if (win.konami(e)) { e.accepted = true; return }
            if (e.key === Qt.Key_Escape) {
                if (switcher.shown) switcher.close()
                else if (charms.shown) charms.close()
                else if (bgMenu.shown) bgMenu.close()
                else if (tileEditor.open) tileEditor.close()
                else if (stackPanel.shown) stackPanel.close()
                else if (win.pcSettingsOpen) win.closePcSettings()
                else if (win.settingsOpen) win.settingsOpen = false
                else if (win.selectedKey || win.selectedApp) { win.selectedKey = ""; win.selectedApp = "" }
                else if (win.editing) win.editing = false
                else if (win.view === "apps") { win.view = "start"; appsView.clear() }
                else win.hideShell()
                e.accepted = true
                return
            }
            // Как в Windows 8: начали печатать на Пуске — сразу поиск
            if (win.view === "start" && e.text.length === 1 && e.text.trim().length === 1 && !(e.modifiers & (Qt.ControlModifier | Qt.AltModifier))) {
                win.view = "apps"
                appsView.startSearch(e.text)
                e.accepted = true
            }
        }

        // Заголовок
        Text {
            id: header
            x: 120 * win.scale
            y: 46 * win.scale
            text: win.view === "apps" ? "Приложения" : "Пуск"
            color: Theme.fg
            font.family: Theme.font
            font.weight: Font.Light
            font.pixelSize: 56 * win.scale
            opacity: win.launching ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: 200 } }
        }

        UserMenu {
            id: userMenu
            anchors.right: parent.right
            anchors.rightMargin: 60 * win.scale
            y: 52 * win.scale
            uiScale: win.scale
            visible: opacity > 0
            opacity: win.view === "start" ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 200 } }
            onPersonalize: win.settingsOpen = true
            onPcSettings: win.openPcSettings("personalization", "")
        }

        StartView {
            id: startView
            anchors.fill: parent
            anchors.topMargin: 150 * win.scale
            anchors.bottomMargin: 96 * win.scale
            uiScale: win.scale
            pulse: AudioLevel.running ? AudioLevel.bass : 0
            glassBackdrop: Theme.tileStyle === "glass" ? glassBackdrop : null
            pointer: hoverPt.point.position
            groups: win.groups
            editing: win.editing
            selectedKey: win.selectedKey
            moreTiles: Theme.moreTiles
            opacity: win.view === "start" ? 1 : 0
            enabled: win.view === "start"
            transform: Translate { y: win.view === "start" ? 0 : -win.height * 0.35; Behavior on y { NumberAnimation { duration: 520; easing.type: Theme.easeOut } } }
            Behavior on opacity { NumberAnimation { duration: 320 } }
            onActivated: (tile, rect) => {
                if (win.editing || tile.type !== "app") sounds.play("click")
                if (win.editing) { win.selectedKey = win.selectedKey === tile.key ? "" : tile.key; return }
                if (tile.type === "app") win.launchApp(tile.appId, rect)
                else if (tile.type === "custom") win.launchCustom(tile, rect)
                else if (tile.type === "stack") stackPanel.open(tile, rect)
                else if (tile.type === "folder") win.openFolder(tile.folder)
                else if (tile.type === "music") Media.playPause()
                else if (tile.type === "pomodoro") Pomodoro.toggle()
                else if (tile.type === "weather") { if (Weather.place) Weather.refresh(); else win.openPcSettings("personalization", "weather") }
                else if (tile.type === "updates") {
                    const sw = Apps.firstOf(["org.kde.discover", "org.gnome.Software", "octopi", "pamac-manager", "org.manjaro.pamac.manager"])
                    if (sw) win.launchApp(sw, rect); else Updates.refresh()
                }
                else if (tile.type === "notifications") win.openNotificationCenter()
            }
            onContextRequested: (tile) => { win.editing = true; win.selectedKey = tile.key }
            onMoved: (key, g, i) => win.move(key, g, i)
            onMerged: (key, target) => win.merge(key, target)
            onRenamed: (gi, title) => win.renameGroup(gi, title)
            onBackgroundClicked: { win.selectedKey = ""; if (win.editing) win.editing = false }
            onBackgroundMenu: (x, y) => {
                const p = startView.mapToItem(null, x, y)
                bgMenu.openAt(p.x, p.y, [{ id: "wallpaper", text: "Сменить обои…" }, { id: "personalize", text: "Персонализация" },
                                         { id: "pcsettings", text: "Параметры ПК" },
                                         { id: "edit", text: win.editing ? "Закончить правку" : "Изменить плитки" }])
            }
        }

        AppsView {
            id: appsView
            anchors.fill: parent
            anchors.topMargin: 150 * win.scale
            anchors.bottomMargin: 96 * win.scale
            uiScale: win.scale
            shown: win.view === "apps"
            selectedApp: win.selectedApp
            pinnedCheck: function (id) { return win.isPinned(id) }
            onLaunch: (appId) => { win.selectedApp = ""; win.launchApp(appId) }
            onContextRequested: (appId) => win.selectedApp = (win.selectedApp === appId ? "" : appId)
            onBack: { win.view = "start"; appsView.clear() }
            onDone: { if (Store.settings.hideAfterLaunch !== false && !Shell.windowed) win.hideShell(); else { win.view = "start"; appsView.clear(); startView.enter() } }
        }

        // Стрелка вниз/вверх, как в Windows 8.1
        RoundButton {
            x: 120 * win.scale
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 34 * win.scale
            size: 38 * win.scale
            glyph: win.view === "apps" ? "M6 13l6-6 6 6" : "M6 9l6 6 6-6"
            label: win.view === "apps" ? "" : ""
            visible: !win.editing && !win.selectedApp
            accessibleName: win.view === "apps" ? "К начальному экрану" : "Все приложения"
            onClicked: {
                if (win.view === "apps") { win.view = "start"; appsView.clear() }
                else win.view = "apps"
            }
        }
    }

    // Ближний слой снега — поверх плиток, но под панелями
    Loader {
        anchors.fill: parent
        active: Theme.snow
        sourceComponent: Snow { front: true; uiScale: win.scale; pointer: hoverPt.point.position; running: win.visible && !win.launching }
    }

    // Ретро-режим: всё, что на Пуске, — через «кинескоп»
    Loader {
        anchors.fill: parent
        active: win.retro
        z: 5
        sourceComponent: Item {
            ShaderEffectSource { id: crtSrc; sourceItem: rootFocus; hideSource: true; visible: false }
            Rectangle { anchors.fill: parent; color: "#000000" }
            ShaderEffect {
                anchors.fill: parent
                property var source: crtSrc
                property size resolution: Qt.size(width, height)
                property real pixel: Math.max(3, Math.round(4 * win.scale))
                property real time: 0
                property color phosphor: "#FFB000"
                fragmentShader: "qrc:/qt/qml/Tessera/shaders/retro.frag.qsb"
                NumberAnimation on time { from: 0; to: 1000; duration: 1000000; loops: Animation.Infinite }
            }
            Text {
                anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 24 * win.scale
                text: "РЕТРО · ↑↑↓↓←→←→BA — выйти"
                color: "#FFB000"; opacity: 0.6
                font.family: "monospace"; font.pixelSize: 15 * win.scale
            }
        }
    }

    // Панель команд снизу
    AppBar {
        id: appBar
        anchors.left: parent.left
        anchors.right: parent.right
        uiScale: win.scale
        shown: (win.view === "start" && win.editing) || (win.view === "apps" && win.selectedApp !== "")
        commands: {
            if (win.view === "apps" && win.selectedApp) {
                const pinned = win.isPinned(win.selectedApp)
                return [{ id: "pinapp", text: pinned ? "Открепить от начального экрана" : "Закрепить на начальном экране", glyph: pinned ? "unpin" : "pin" },
                        { id: "open", text: "Открыть", glyph: "open" }]
            }
            const f = win.findTile(win.selectedKey)
            if (!f) {
                const missing = win.builtinTiles.filter(b => !win.hasBuiltin(b))
                const menu = missing.map(b => ({ id: "add:" + b.type + (b.folder ? ":" + b.folder : ""), text: b.name }))
                menu.push({ id: "addcustom", text: "Своя плитка…" })
                return [{ id: "add", text: "Добавить плитку", glyph: "add", menu },
                        { id: "done", text: "Готово", glyph: "check", right: true }]
            }
            const out = [{ id: "configure", text: "Настроить плитку", glyph: "edit" },
                         { id: "unpin", text: "Открепить", glyph: "unpin" }]
            const sizes = Pack.sizesFor(f.tile.type)
            out.push({ id: "size", text: "Размер: " + Pack.sizeName(f.tile.size).toLowerCase(), glyph: "resize", menu: sizes.map(s => ({ id: "size:" + s, text: Pack.sizeName(s), checked: s === f.tile.size })) })
            if (f.tile.type === "photos") {
                out.push({ id: "pickphotos", text: "Выбрать фото…", glyph: "photos" })
                if (f.tile.photos && f.tile.photos.length > 0)
                    out.push({ id: "clearphotos", text: "Все фото из «Изображений»", glyph: "reset" })
            }
            if (f.tile.type === "stack") out.push({ id: "ungroup", text: "Разобрать папку", glyph: "open" })
            if (f.tile.type === "pomodoro") out.push({ id: "pomoreset", text: "Сбросить таймер", glyph: "live" })
            if (f.tile.type !== "app" && f.tile.type !== "custom" && f.tile.type !== "folder" && f.tile.type !== "stack" && f.tile.type !== "pomodoro")
                out.push({ id: "live", text: f.tile.still ? "Включить живую плитку" : "Выключить живую плитку", glyph: "live" })
            out.push({ id: "done", text: "Готово", glyph: "check", right: true })
            return out
        }
        onCommand: (id) => {
            if (id === "done") { win.editing = false; win.selectedKey = ""; tileEditor.open = false }
            else if (id === "configure") win.openTileEditor(win.selectedKey)
            else if (id === "unpin") { if (tileEditor.tileKey === win.selectedKey) tileEditor.open = false; win.unpin(win.selectedKey) }
            else if (id === "live") win.toggleLive(win.selectedKey)
            else if (id === "pickphotos") win.pickPhotos()
            else if (id === "clearphotos") win.setPhotos(win.selectedKey, [])
            else if (id === "ungroup") win.ungroup(win.selectedKey)
            else if (id === "pomoreset") Pomodoro.reset()
            else if (id === "addcustom") win.addCustomTile()
            else if (id.startsWith("add:")) { const p = id.split(":"); win.addBuiltin(p[1], p[2]) }
            else if (id.startsWith("size:")) win.resize(win.selectedKey, id.slice(5))
            else if (id === "pinapp") { if (win.isPinned(win.selectedApp)) win.unpinApp(win.selectedApp); else win.pin(win.selectedApp); win.selectedApp = "" }
            else if (id === "open") { const a = win.selectedApp; win.selectedApp = ""; win.launchApp(a) }
        }
    }

    // Мультивыбор фото для плитки «Фотографии»: замена прежнего выбора целиком.
    FileDialog {
        id: photoPicker
        title: "Фотографии для плитки"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp *.bmp)"]
        currentFolder: "file://" + Launcher.folder("pictures")
        onAccepted: {
            const urls = []
            const files = selectedFiles
            for (let i = 0; files && i < files.length; i++) urls.push(files[i].toString())
            win.setPhotos(win.photoPickKey, urls)
            win.photoPickKey = ""
        }
        onRejected: win.photoPickKey = ""
    }

    // Боковая панель «Плитка»: общие свойства и настройки своей плитки.
    TileEditor {
        id: tileEditor
        uiScale: win.scale
        onClose: {
            tileEditor.open = false
            rootFocus.forceActiveFocus()
        }
        onFieldChanged: (key, field, value) => win.setTileField(key, field, value)
    }

    StackPanel {
        id: stackPanel
        z: 800
        uiScale: win.scale
        onLaunch: (appId, r) => { stackPanel.close(); win.launchApp(appId, r) }
        onTakeOut: (sk, tk) => win.takeOut(sk, tk)
        onRename: (sk, title) => win.renameStack(sk, title)
    }

    // Заставка запуска
    Rectangle {
        id: splash
        property string appId
        property string icon
        property bool custom: false
        property string action: "url"
        property string target: ""
        property bool terminal: false
        property rect from: Qt.rect(0, 0, 0, 0)
        property bool waitingForWindow: false
        z: 950
        visible: false
        function play() {
            waitingForWindow = false
            splashFallback.stop()
            out.stop()
            outHide.stop()
            x = from.x; y = from.y; width = from.width; height = from.height
            opacity = 1; ico.scale = 0.6; ico.opacity = 0
            visible = true
            grow.restart()
        }
        function reset() { waitingForWindow = false; splashFallback.stop(); grow.stop(); out.stop(); outHide.stop(); visible = false }
        function fadeOut() { out.restart() }
        function fadeOutAndHide() { outHide.restart() }
        Timer {
            id: splashFallback
            repeat: false
            onTriggered: if (splash.waitingForWindow) win.completeLaunch()
        }
        Image {
            id: ico
            anchors.centerIn: parent
            width: 128 * win.scale; height: width
            sourceSize: Qt.size(256, 256)
            source: splash.icon ? Theme.iconSource(splash.icon) : ""
            mipmap: true
        }
        SequentialAnimation {
            id: grow
            ParallelAnimation {
                NumberAnimation { target: splash; property: "x"; to: 0; duration: 420; easing.type: Easing.OutQuint }
                NumberAnimation { target: splash; property: "y"; to: 0; duration: 420; easing.type: Easing.OutQuint }
                NumberAnimation { target: splash; property: "width"; to: win.width; duration: 420; easing.type: Easing.OutQuint }
                NumberAnimation { target: splash; property: "height"; to: win.height; duration: 420; easing.type: Easing.OutQuint }
                SequentialAnimation {
                    PauseAnimation { duration: 120 }
                    ParallelAnimation {
                        NumberAnimation { target: ico; property: "opacity"; to: 1; duration: 260 }
                        NumberAnimation { target: ico; property: "scale"; to: 1; duration: 420; easing.type: Easing.OutBack }
                    }
                }
            }
            PauseAnimation { duration: 260 }
            ScriptAction { script: win.finishLaunch() }
        }
        NumberAnimation { id: out; target: splash; property: "opacity"; to: 0; duration: 300; onFinished: splash.visible = false }
        NumberAnimation { id: outHide; target: splash; property: "opacity"; to: 0; duration: 220; onFinished: { splash.visible = false; win.hideShellImmediate() } }
    }

    PopupMenu {
        id: bgMenu
        anchors.fill: parent
        uiScale: win.scale
        onPicked: (id) => {
            if (id === "wallpaper") win.openPcSettings("personalization", "wallpaper")
            else if (id === "personalize") win.settingsOpen = true
            else if (id === "pcsettings") win.openPcSettings("personalization", "")
            else if (id === "edit") { win.editing = !win.editing; win.selectedKey = "" }
        }
    }

    // Перетащили картинку на Пуск — она становится обоями
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onEntered: (d) => { d.accepted = d.hasUrls && d.urls.some(u => Theme.isImageUrl(u)) }
        onDropped: (d) => {
            const u = d.urls.find(x => Theme.isImageUrl(x))
            if (u) { Theme.useImage(u.toString()); sounds.play("click"); d.acceptProposedAction() }
        }
    }

    Charms {
        id: charms
        anchors.fill: parent
        z: 860
        uiScale: win.scale
        onSearch: { win.view = "apps"; appsView.startSearch("") }
        onHome: { if (win.view !== "start") { win.view = "start"; appsView.clear() } else if (!Shell.windowed) win.hideShell() }
        onPersonalize: win.settingsOpen = true
        onPcSettings: win.openPcSettings("personalization", "")
        onWallpaper: win.openPcSettings("personalization", "wallpaper")
    }

    WindowSwitcher {
        id: switcher
        anchors.fill: parent
        z: 880
        uiScale: win.scale
        onActivated: {
            if (!Shell.windowed) win.hideShell()
            else rootFocus.forceActiveFocus()
        }
        onClosed: rootFocus.forceActiveFocus()
    }

    GlanceScreen {
        id: glance
        anchors.fill: parent
        z: 900
        uiScale: win.scale
        wallpaperOffset: startView.scrollX
        pointer: hoverPt.point.position
        idleMinutes: Theme.glanceEnabled ? Theme.glanceMinutes : 0
        idleArmed: win.visible && win.view === "start" && !win.editing && !win.launching && !win.settingsOpen && !charms.shown
        onDismissed: { win.wake(); rootFocus.forceActiveFocus() }
    }

    SettingsPane {
        id: settings
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Math.min(parent.width, 420 * win.scale)
        x: win.settingsOpen ? parent.width - width : parent.width
        visible: x < parent.width
        uiScale: win.scale
        Behavior on x { NumberAnimation { duration: 380; easing.type: Theme.easeOut } }
        onClose: win.settingsOpen = false
        onPlaySound: (name) => sounds.preview(name)
        onOpenPcSettings: (category, reveal) => win.openPcSettings(category, reveal)
    }

    PcSettings {
        id: pcSettingsView
        anchors.fill: parent
        z: 940
        uiScale: win.scale
        shown: win.pcSettingsOpen
        category: win.pcSettingsCategory
        reveal: win.pcSettingsReveal
        onClose: win.closePcSettings()
        onResetLayout: win.resetLayout()
    }

    // Отдельные layer-shell окна не должны быть transient к экрану «Пуск»:
    // иначе Qt не показывает их, пока «Пуск» скрыт (Super+V и уведомления
    // на рабочем столе).
    NotificationToast {
        uiScale: win.scale
        transientParent: null
    }

    ClipboardPanel {
        id: clipboardPanel
        uiScale: win.scale
        transientParent: null
    }

    // Центр уведомлений: отдельная layer-shell панель у правого края, работает
    // и при скрытом Пуске (команда `tessera-shell notifications`).
    NotificationCenter {
        id: notificationCenter
        uiScale: win.scale
        transientParent: null
    }

    // OSD громкости/микрофона/яркости: отдельное layer-shell окно, поэтому
    // работает и при скрытом Пуске.
    Osd {
        id: osd
        uiScale: win.scale
        transientParent: null
    }

    // Отладочный путь только для --view popover:<режим>: вне настоящей панели
    // задач показываем всплывающую панель отдельным окном, которое --screenshot
    // накладывает на снимок главного окна.
    Loader {
        id: debugPopoverLoader
        active: Shell.windowed && Shell.startView.startsWith("popover:")
        sourceComponent: TaskbarPopover {
            objectName: "tesseraDebugOverlay"
            uiScale: win.scale
            barHeight: Math.round(Theme.taskbarBaseHeight * win.scale)
            Component.onCompleted: open(Shell.startView.substring(8))
        }
    }

    // Отладочный путь --view notifications: центр уведомлений открывается
    // отдельным окном, --screenshot накладывает его у правого края.
    Loader {
        active: Shell.windowed && Shell.startView === "notifications"
        sourceComponent: NotificationCenter {
            uiScale: win.scale
            height: win.height
            autoOpen: true
        }
    }

    Loader {
        active: Toplevels.hasLayerShell && Theme.taskbar && (Toplevels.inTesseraSession || Shell.taskbarFlag) && !Shell.windowed
        sourceComponent: Taskbar { uiScale: win.scale; transientParent: null }
    }

    Instantiator {
        active: Toplevels.hasLayerShell && (Toplevels.inTesseraSession || Shell.taskbarFlag) && !Shell.windowed
        model: Qt.application.screens
        delegate: DesktopWallpaper {
            required property var modelData
            targetScreen: modelData
        }
    }

    onActiveChanged: {
        wake()
        Sys.active = win.visible && win.active || Shell.windowed
        Media.active = Sys.active
    }
    Component.onDestruction: Store.flush()
}
