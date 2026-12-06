.pragma library
// Раскладка плиток группы в сетку: заполнение по столбцам сверху вниз, как в Windows 8.
// Размеры в клетках: маленькая 1×1, средняя 2×2, широкая 4×2, большая 4×4.

function dims(size) {
    switch (size) {
    case "small": return [1, 1]
    case "wide": return [4, 2]
    case "large": return [4, 4]
    default: return [2, 2]
    }
}

function pack(tiles, rows) {
    const occ = []
    const isFree = function (x, y, w, h) {
        if (y + h > rows) return false
        for (let i = 0; i < w; i++) {
            const col = occ[x + i]
            if (!col) continue
            for (let j = 0; j < h; j++) if (col[y + j]) return false
        }
        return true
    }
    const mark = function (x, y, w, h) {
        for (let i = 0; i < w; i++) {
            if (!occ[x + i]) occ[x + i] = []
            for (let j = 0; j < h; j++) occ[x + i][y + j] = true
        }
    }
    const pos = []
    let cols = 0
    for (let k = 0; k < tiles.length; k++) {
        let d = dims(tiles[k].size)
        if (d[1] > rows) d = [2, 2]
        const w = d[0], h = d[1]
        const ax = w >= 2 ? 2 : 1, ay = h >= 2 ? 2 : 1
        let done = false
        for (let x = 0; !done && x < 4000; x += ax) {
            for (let y = 0; y + h <= rows; y += ay) {
                if (isFree(x, y, w, h)) {
                    mark(x, y, w, h)
                    pos.push({ x: x, y: y, w: w, h: h })
                    cols = Math.max(cols, x + w)
                    done = true
                    break
                }
            }
        }
    }
    return { pos: pos, cols: Math.max(cols, 2) }
}

// Какие размеры разрешены для плитки
function sizesFor(type) {
    switch (type) {
    case "clock": return ["medium", "wide", "large"]
    case "photos": return ["medium", "wide", "large"]
    case "music": return ["medium", "wide"]
    case "system": return ["medium", "wide"]
    case "updates": return ["medium", "wide"]
    case "notifications": return ["medium", "wide"]
    case "weather": return ["medium", "wide"]
    case "pomodoro": return ["small", "medium"]
    case "folder": return ["small", "medium"]
    case "stack": return ["medium", "wide"]
    case "custom": return ["small", "medium", "wide", "large"]
    default: return ["small", "medium", "wide"]
    }
}

function sizeName(size) {
    return ({ small: "Маленький", medium: "Средний", wide: "Широкий", large: "Крупный" })[size] || size
}

function uid() { return Math.random().toString(36).slice(2, 10) }
