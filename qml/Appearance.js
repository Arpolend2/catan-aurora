.pragma library

function texture(mode) {
    return mode === 1 ? "tundra" : mode === 2 ? "oct0" : "sea"
}

function terrainColor(mode) {
    return mode === 1 ? "#a8bab3" : mode === 2 ? "#d9b876" : "#326779"
}

function isWater(resource) {
    return resource === 6 || resource === 9 || resource === 10 || resource === 11
}

function terrainMode(resource, mode, fixedSea) {
    if (resource === 9) return 2
    if (resource === 10) return 1
    if (resource === 11) return fixedSea || mode === 0 ? 2 : mode
    return fixedSea ? 0 : mode
}

function terrainTexture(resource, mode, fixedSea) {
    return isWater(resource) ? texture(terrainMode(resource, mode, fixedSea)) : "oct" + resource
}

function background(mode) {
    return mode === 1 ? ["#a9bcb7", "#778e89", "#536e6a"] :
           mode === 2 ? ["#e6cc92", "#c5a16a", "#8d6949"] :
                        ["#28667f", "#1c4c6c", "#142e4b"]
}

function mapIds(mode) {
    if (mode === 1) return [0, 11, 12]
    if (mode === 2) return [0, 8, 9, 5, 10]
    return [0, 1, 2, 3, 5, 7]
}

function mapNames(mode) {
    if (mode === 1)
        return ["Якутский алас", "Земля Санникова", "Остров надежды"]
    if (mode === 2)
        return ["Оазис в пустыне", "Путь через Сахару", "Затерянные в песках",
                "Случайная пустыня", "Земля обетованная"]
    return ["Остров", "Дальние острова", "Архипелаг", "Большие острова", "Случайные острова", "Туманные острова"]
}

function mapName(layout, mode, customName) {
    if (layout === 6) return customName || "Своя карта"
    var index = mapIds(mode).indexOf(layout)
    if (index >= 0) return mapNames(mode)[index]
    var legacyNames = ["Остров", "Дальние острова", "Архипелаг", "Большие острова",
                       "Пустыни", "Случайные острова", "Своя карта", "Туманные острова",
                       "Путь через Сахару", "Затерянные в песках",
                       "Земля обетованная", "Земля Санникова", "Остров надежды"]
    return legacyNames[layout] || "Карта"
}

function village(mode) {
    return mode === 1 ? "острог" : mode === 2 ? "лагерь" : "поселение"
}

function villages(mode) {
    return mode === 1 ? "Остроги" : mode === 2 ? "Лагеря" : "Поселения"
}

function villagesGenitive(mode) {
    return mode === 1 ? "острогов" : mode === 2 ? "лагерей" : "поселений"
}

function portrait(player, mode, square) {
    return "qrc:/images/ruler" + (mode === 2 ? "-south" : "") +
           (square ? "-square" : "") + player + ".png"
}

function status(text, mode) {
    var normal = ["Дмитрий Донской", "Иван Грозный", "Пётр Великий", "Товарищ Сталин"]
    var south = ["Халиф Омар", "Хасан ибн ас-Саббах", "Сулейман Великолепный", "Имам Хомейни"]
    for (var i = 0; i < normal.length; ++i)
        text = mode === 2 ? text.split(normal[i]).join(south[i]) :
                            text.split(south[i]).join(normal[i])
    if (mode === 0)
        return text
    return text.replace(/первое поселение/g, "первый " + village(mode))
               .replace(/второе поселение/g, "второй " + village(mode))
               .replace(/поселением/g, mode === 1 ? "острогом" : "лагерем")
               .replace(/поселений/g, villagesGenitive(mode))
               .replace(/поселения/g, mode === 1 ? "острога" : "лагеря")
               .replace(/поселение/g, village(mode))
}

function camel(ctx, x, color) {
    ctx.save()
    ctx.translate(x, 0)
    ctx.lineWidth = 0.025
    ctx.lineJoin = "round"
    ctx.lineCap = "round"
    ctx.strokeStyle = "#493729"
    ctx.fillStyle = "#bd8951"
    ctx.beginPath()
    ctx.moveTo(-0.25, -0.02)
    ctx.quadraticCurveTo(-0.2, -0.18, -0.13, -0.16)
    ctx.quadraticCurveTo(-0.08, -0.13, -0.06, -0.08)
    ctx.quadraticCurveTo(0.01, -0.22, 0.08, -0.15)
    ctx.lineTo(0.14, -0.08)
    ctx.lineTo(0.2, -0.23)
    ctx.lineTo(0.19, -0.32)
    ctx.lineTo(0.27, -0.35)
    ctx.lineTo(0.32, -0.3)
    ctx.lineTo(0.26, -0.27)
    ctx.lineTo(0.25, -0.08)
    ctx.lineTo(0.2, 0.04)
    ctx.lineTo(0.17, 0.2)
    ctx.lineTo(0.12, 0.2)
    ctx.lineTo(0.12, 0.06)
    ctx.lineTo(-0.1, 0.06)
    ctx.lineTo(-0.14, 0.2)
    ctx.lineTo(-0.19, 0.2)
    ctx.lineTo(-0.18, 0.05)
    ctx.closePath()
    ctx.fill()
    ctx.stroke()
    ctx.fillStyle = color
    ctx.fillRect(-0.1, -0.08, 0.18, 0.09)
    ctx.strokeRect(-0.1, -0.08, 0.18, 0.09)
    ctx.restore()
}

function drawRoute(ctx, mode, length, color) {
    ctx.save()
    ctx.scale(length, length)
    if (mode === 2) {
        ctx.scale(0.72, 0.72)
        camel(ctx, -0.35, color)
        camel(ctx, 0.32, color)
    } else {
        ctx.lineWidth = 0.025
        ctx.lineJoin = "round"
        ctx.lineCap = "round"
        ctx.strokeStyle = "#493729"
        ctx.fillStyle = "#e7e7db"
        ctx.beginPath()
        ctx.moveTo(-0.5, 0.03)
        ctx.lineTo(-0.44, -0.09)
        ctx.lineTo(-0.39, -0.08)
        ctx.lineTo(-0.37, -0.18)
        ctx.lineTo(-0.31, -0.12)
        ctx.lineTo(-0.22, -0.11)
        ctx.quadraticCurveTo(-0.07, -0.13, -0.06, 0.02)
        ctx.lineTo(-0.1, 0.11)
        ctx.lineTo(-0.14, 0.11)
        ctx.lineTo(-0.14, 0.04)
        ctx.lineTo(-0.29, 0.04)
        ctx.lineTo(-0.32, 0.12)
        ctx.lineTo(-0.36, 0.12)
        ctx.lineTo(-0.35, 0.02)
        ctx.closePath()
        ctx.fill()
        ctx.stroke()
        ctx.fillStyle = "#65716c"
        ctx.beginPath()
        ctx.moveTo(-0.44, -0.08)
        ctx.lineTo(-0.39, -0.08)
        ctx.lineTo(-0.37, -0.18)
        ctx.lineTo(-0.31, -0.11)
        ctx.lineTo(-0.34, -0.04)
        ctx.closePath()
        ctx.fill()
        ctx.fillStyle = color
        ctx.fillRect(-0.23, -0.1, 0.05, 0.15)
        ctx.beginPath()
        ctx.moveTo(-0.06, 0.01)
        ctx.lineTo(0.14, 0.09)
        ctx.moveTo(0.03, 0.18)
        ctx.lineTo(0.45, 0.18)
        ctx.lineTo(0.49, 0.13)
        ctx.moveTo(0.12, 0.18)
        ctx.lineTo(0.12, 0.04)
        ctx.lineTo(0.4, 0.04)
        ctx.lineTo(0.4, 0.18)
        ctx.stroke()
        ctx.fillStyle = color
        ctx.fillRect(0.15, -0.05, 0.22, 0.09)
        ctx.strokeRect(0.15, -0.05, 0.22, 0.09)
    }
    ctx.restore()
}
