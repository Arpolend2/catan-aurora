import QtQuick 2.6
import Sailfish.Silica 1.0
import Aurora.Controls 1.0 as Aurora
import "Appearance.js" as Appearance

ApplicationWindow {
    id: application
    readonly property var playerColors: ["#e7c44c", "#e4544f", "#66b96d", "#58a4e8"]
    readonly property var standardMapIds: Appearance.mapIds(game.appearanceMode)
    readonly property var standardMapNames: Appearance.mapNames(game.appearanceMode)
    readonly property string displayStatus: Appearance.status(game.status, game.gameAppearanceMode)
    readonly property var playerScores: game.playerNames.length ? game.scores : []
    property int menuPlayers: 2
    property int menuBots: 0
    property int menuBotDifficulty: 1
    property int menuMapIndex: 0
    property bool menuBalanced: false
    readonly property bool menuCanStart: menuBots >= 0 && menuBots < menuPlayers &&
                                        menuMapIndex >= 0 && menuMapIndex <
                                        standardMapIds.length + game.mapEditor.savedNames.length
    readonly property string menuMapName: menuMapIndex < 0 ? "" :
        menuMapIndex < standardMapNames.length ? standardMapNames[menuMapIndex] :
        menuMapIndex - standardMapNames.length < game.mapEditor.savedNames.length
            ? game.mapEditor.savedNames[menuMapIndex - standardMapNames.length] : ""
    function startSelectedGame() {
        if (menuMapIndex >= standardMapIds.length)
            game.startCustomGame(menuPlayers, menuBots, menuMapIndex - standardMapIds.length, menuBotDifficulty)
        else
            game.startGame(menuPlayers, menuBalanced, standardMapIds[menuMapIndex], menuBots, menuBotDifficulty)
    }
    readonly property color turnAccent: game.started && game.activePlayer > 0
                                       ? playerColors[game.activePlayer - 1] : Theme.highlightColor
    palette.highlightColor: turnAccent
    palette.secondaryHighlightColor: game.started ? turnAccent : Theme.secondaryHighlightColor
    palette.highlightBackgroundColor: game.started ? turnAccent : Theme.highlightBackgroundColor

    cover: Component {
        AppCover {
            gameBridge: game
            palette.highlightColor: application.turnAccent
            editorMode: application.pageStack.currentPage !== null &&
                        application.pageStack.currentPage.objectName === "mapEditorPage"
            menuPlayers: application.menuPlayers
            menuBots: application.menuBots
            menuMapName: application.menuMapName
            menuLayoutName: application.menuMapIndex >= application.standardMapIds.length
                            ? "Авторская раскладка" :
                              application.menuBalanced ? "Сбалансированная" : "Случайная"
            menuCanStart: application.menuCanStart
            onStartRequested: application.startSelectedGame()
            onResumeRequested: game.loadGame()
        }
    }

    allowedOrientations: Orientation.All
    _defaultPageOrientations: Orientation.All

    property Item menuPageItem
    property Item gamePageItem

    MouseArea {
        objectName: "mouseNavigation"
        anchors.fill: parent
        z: 100
        acceptedButtons: Qt.BackButton | Qt.ForwardButton
        property int lastButton: 0
        function navigate(forward) {
            var stack = application.pageStack
            var current = stack.currentPage
            if (!current || stack.busy || game.leavingGame)
                return
            if (current.navigateWithMouse && current.navigateWithMouse(forward))
                return
            if (forward && stack.forwardNavigation)
                stack.navigateForward(PageStackAction.Animated)
            else if (!forward && stack.backNavigation)
                stack.navigateBack(PageStackAction.Animated)
        }
        onPressed: {
            lastButton = mouse.button
            if (mouse.button === Qt.BackButton || mouse.button === Qt.ForwardButton)
                navigate(mouse.button === Qt.ForwardButton)
        }
    }

    Connections {
        target: game
        onAppearanceChanged: application.menuMapIndex = 0
        onStateChanged: {
            if (game.started && !game.leavingGame &&
                    (!application.gamePageItem || application.gamePageItem.status === PageStatus.Inactive ||
                     application.pageStack.currentPage === application.menuPageItem)) {
                if (application.menuPageItem) application.menuPageItem.menuSettingsOpen = false
                application.gamePageItem = application.pageStack.push(mainScreen, { gamePage: true },
                                                                      PageStackAction.Immediate)
            } else if (!game.started && application.gamePageItem) {
                if (application.pageStack.currentPage !== application.menuPageItem)
                    application.pageStack.pop(application.menuPageItem)
                application.gamePageItem = null
            }
        }
    }
    Connections {
        target: application.pageStack
        onCurrentPageChanged: {
            if (application.pageStack.currentPage === application.menuPageItem && game.started)
                game.returnToMenu()
        }
    }

    initialPage: mainScreen
    Component {
        id: mainScreen
        Page {
            id: page
            property bool gamePage: false
            objectName: gamePage ? "gamePage" : "mainPage"
            enabled: !game.leavingGame
            backNavigation: gamePage && !game.leavingGame
            forwardNavigation: false
            Component.onCompleted: {
                if (!gamePage) application.menuPageItem = page
            }
            property var resourceIcons: ["sheep", "stone", "clay", "wood", "wheat"]
            readonly property var resourceColors: ["#7dba65", "#7c8790", "#b76c45", "#39714d", "#d9b84e"]
            readonly property var playerColors: application.playerColors
            readonly property var standardMapIds: application.standardMapIds
            property alias menuSettingsOpen: newGameMenu.opened
            function navigateWithMouse(forward) {
                if (forward)
                    return false
                if (menuSettingsOpen) {
                    newGameMenu.close()
                    return true
                }
                return false
            }

            PromoBoard {
                anchors.fill: parent
                visible: !page.gamePage
                animating: !page.gamePage && page.status === PageStatus.Active
            }

            Aurora.SplitView {
                id: gameSplitView
                objectName: "gameSplitView"
                anchors.fill: parent
                visible: page.gamePage
                Component.onCompleted: if (page.gamePage)
                    push(gamePane, {}, 12, Aurora.SplitView.Immediate)
            }

            Loader {
                id: menuHost
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Math.min(Theme.dp(300), page.width - Theme.dp(32))
                active: !page.gamePage
                sourceComponent: menuPane
            }
            NewGameMenu {
                id: newGameMenu
                settings: application
                gameBridge: game
                onStartRequested: {
                    close()
                    application.startSelectedGame()
                }
            }
            Connections {
                target: game.mapEditor
                onChanged: {
                    if (application.menuMapIndex >= application.standardMapIds.length +
                            game.mapEditor.savedNames.length)
                        application.menuMapIndex = 0
                }
            }
            Component {
                id: menuPane
                SilicaFlickable {
                    id: mainMenu
                    objectName: "mainMenu"
                    property string linkError: ""
                    clip: true
                    contentHeight: Math.max(height, menuButtons.height + 2 * Theme.paddingLarge)
                    onHeightChanged: {
                        cancelFlick()
                        contentY = 0
                    }
                    Rectangle {
                        parent: mainMenu
                        anchors.fill: parent
                        z: -1
                        color: Theme.rgba(page.palette.overlayBackgroundColor, 0.94)
                    }
                    Column {
                        id: menuButtons
                        x: Theme.horizontalPageMargin
                        y: Math.max(Theme.paddingLarge, (mainMenu.height - height) / 2)
                        width: parent.width - 2 * x
                        spacing: Theme.paddingMedium
                        Button {
                            objectName: "continueGameButton"
                            width: parent.width
                            text: "Продолжить"
                            enabled: game.hasSavedGame && !game.saving
                            onClicked: game.loadGame()
                        }
                        Button {
                            id: newGameButton
                            objectName: "newGameButton"
                            width: parent.width
                            text: "Новая игра"
                            onClicked: newGameMenu.open(newGameButton)
                        }
                        Button {
                            objectName: "settingsButton"
                            width: parent.width
                            text: "Настройки"
                            onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
                        }
                        Button {
                            objectName: "createMapButton"
                            width: parent.width
                            text: "Конструктор карт"
                            onClicked: {
                                game.mapEditor.beginNew()
                                pageStack.push(Qt.resolvedUrl("MapEditor.qml"), { editor: game.mapEditor })
                            }
                        }
                        Button {
                            objectName: "rulesButton"
                            readonly property url rulesUrl: "https://www.mosigra.ru/download/rules/catan-rules.pdf"
                            width: parent.width
                            text: "Правила"
                            onClicked: mainMenu.linkError = Qt.openUrlExternally(rulesUrl) ? "" : "Не удалось открыть ссылку."
                        }
                        Label {
                            width: parent.width
                            visible: mainMenu.linkError.length > 0
                            text: mainMenu.linkError
                            color: Theme.errorColor
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontSizeExtraSmall
                        }
                        Label {
                            width: parent.width
                            text: application.displayStatus
                            visible: text.length > 0
                            wrapMode: Text.Wrap
                            color: palette.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                        }
                    }
                }
            }


            Component {
                id: gamePane
                Item {
                    id: gamePaneItem
                    property bool landscape: width > height
                    property alias buildAnchor: buildButton
            SilicaFlickable {
                id: gameScroller
                objectName: "gameScroller"
                anchors.top: game.started ? actionBarContainer.bottom : parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                contentHeight: content.height
                clip: true

                Column {
                    id: content
                    width: parent.width
                    spacing: Theme.paddingSmall

                    Column {
                        id: activeGame
                        visible: game.started
                        width: parent.width
                        spacing: Theme.paddingSmall

                        Item {
                            id: gameArea
                            width: parent.width
                            height: gameScroller.height

                            Item {
                                id: boardViewport
                                objectName: "boardViewport"
                                anchors.fill: parent
                                clip: true
                                property real zoom: 1
                                property real offsetX: 0
                                property real offsetY: 0

                                function clampOffsets() {
                                    offsetX = Math.max(width * (1 - zoom), Math.min(0, offsetX))
                                    offsetY = Math.max(height * (1 - zoom), Math.min(0, offsetY))
                                }
                                function zoomAt(value, x, y, anchorX, anchorY) {
                                    zoom = Math.max(1, Math.min(3, value))
                                    offsetX = x - anchorX * zoom
                                    offsetY = y - anchorY * zoom
                                    clampOffsets()
                                }
                                onWidthChanged: clampOffsets()
                                onHeightChanged: clampOffsets()

                            Canvas {
                                id: boardCanvas
                                x: boardViewport.offsetX
                                y: boardViewport.offsetY
                                width: boardViewport.width
                                height: boardViewport.height
                                scale: boardViewport.zoom
                                transformOrigin: Item.TopLeft
                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()

                                function asset(name) {
                                    return "qrc:/images/" + name + ".png"
                                }

                                Component.onCompleted: {
                                    for (var resource = 0; resource < 6; ++resource)
                                        loadImage(asset("oct" + resource))
                                    loadImage(asset("sea"))
                                    loadImage(asset("tundra"))
                                    loadImage(asset("fog"))
                                    for (var icon = 0; icon < page.resourceIcons.length; ++icon)
                                        loadImage(asset(page.resourceIcons[icon]))
                                    for (var number = 2; number <= 12; ++number) {
                                        if (number !== 7)
                                            loadImage(asset("number" + number))
                                    }
                                    loadImage(asset("robber"))
                                    for (var player = 0; player < 4; ++player) {
                                        var color = ["yellow", "red", "green", "blue"][player]
                                        loadImage(asset("road_" + color))
                                        loadImage(asset("house1_" + color))
                                    }
                                }

                                onImageLoaded: requestPaint()

                                function drawPirate(context, x, y, scale) {
                                    context.beginPath()
                                    context.arc(x, y, 27 * scale, 0, Math.PI * 2)
                                    context.fillStyle = "#272a30"
                                    context.fill()
                                    context.fillStyle = "#ffffff"
                                    context.font = "bold " + Math.max(9, 30 * scale) + "px sans-serif"
                                    context.textAlign = "center"
                                    context.textBaseline = "middle"
                                    context.fillText("☠", x, y)
                                }

                                function keyFor(x, y) {
                                    return x + ":" + y
                                }

                                function boardPoint(x, y, scale) {
                                    return {
                                        "x": width / 2 + (y - (game.boardWidth - 1) / 2) * 43.3012701892 * scale,
                                        "y": height / 2 + (x - (game.boardHeight - 1) / 2) * 75 * scale
                                    }
                                }

                                function drawTent(context, x, y, tentWidth, tentHeight, color, scale) {
                                    context.save()
                                    context.translate(x, y)
                                    context.beginPath()
                                    context.moveTo(0, -tentHeight * 0.5)
                                    context.quadraticCurveTo(-tentWidth * 0.5, -tentHeight * 0.3,
                                                             -tentWidth * 0.5, tentHeight * 0.2)
                                    context.quadraticCurveTo(-tentWidth * 0.4, 0,
                                                             -tentWidth * 0.24, -tentHeight * 0.08)
                                    context.quadraticCurveTo(-tentWidth * 0.04, tentHeight * 0.12,
                                                             -tentWidth * 0.025, tentHeight * 0.5)
                                    context.lineTo(tentWidth * 0.025, tentHeight * 0.5)
                                    context.quadraticCurveTo(tentWidth * 0.04, tentHeight * 0.12,
                                                             tentWidth * 0.24, -tentHeight * 0.08)
                                    context.quadraticCurveTo(tentWidth * 0.4, 0,
                                                             tentWidth * 0.5, tentHeight * 0.2)
                                    context.quadraticCurveTo(tentWidth * 0.5, -tentHeight * 0.3,
                                                             0, -tentHeight * 0.5)
                                    context.closePath()
                                    context.fillStyle = color
                                    context.fill()
                                    context.save()
                                    context.clip()
                                    context.fillStyle = "rgba(0, 0, 0, 0.14)"
                                    context.fillRect(0, -tentHeight / 2, tentWidth / 2, tentHeight)
                                    context.restore()
                                    context.strokeStyle = "#33291e"
                                    context.lineWidth = Math.max(0.7, scale)
                                    context.stroke()
                                    context.restore()
                                }

                                onPaint: {
                                    var context = getContext("2d")
                                    context.clearRect(0, 0, width, height)
                                    var sea = context.createLinearGradient(0, 0, width, height)
                                    var backgroundColors = Appearance.background(game.gameAppearanceMode)
                                    sea.addColorStop(0, backgroundColors[0])
                                    sea.addColorStop(0.55, backgroundColors[1])
                                    sea.addColorStop(1, backgroundColors[2])
                                    context.fillStyle = sea
                                    context.fillRect(0, 0, width, height)
                                    if (!game.started)
                                        return

                                    var boardWidth = game.boardHeight === 11 ? 1100 : (game.boardWidth - 1) * 43.3012701892 + 200
                                    var boardHeight = game.boardHeight === 11 ? 960 : (game.boardHeight - 1) * 75 + 200
                                    var scale = Math.max(0.01, Math.min((width - 24) / boardWidth,
                                                                        (height - 24) / boardHeight))
                                    var items = game.boardCells
                                    var points = ({})
                                    var pointCounts = ({})
                                    var cornerX = [86.6025403784, 0, -86.6025403784,
                                                   86.6025403784, 0, -86.6025403784]
                                    var cornerY = [50, 100, 50, -50, -100, -50]
                                    var polygonOrder = [4, 3, 0, 1, 2, 5]
                                    var tileCenters = []

                                    for (var i = 0; i < items.length; ++i) {
                                        var tile = items[i]
                                        if (tile.kind !== "hex")
                                            continue
                                        var center = boardPoint(tile.x, tile.y, scale)
                                        tileCenters.push({"tile": tile, "center": center})
                                        for (var v = 0; v < tile.vertices.length; ++v) {
                                            var vertex = tile.vertices[v]
                                            var key = keyFor(vertex.x, vertex.y)
                                            if (!points[key]) {
                                                points[key] = {"x": 0, "y": 0}
                                                pointCounts[key] = 0
                                            }
                                            points[key].x += center.x + cornerX[v] * scale
                                            points[key].y += center.y + cornerY[v] * scale
                                            pointCounts[key] += 1
                                        }
                                    }

                                    for (var pointKey in points) {
                                        points[pointKey].x /= pointCounts[pointKey]
                                        points[pointKey].y /= pointCounts[pointKey]
                                    }

                                    var terrainColors = ["#c59b57", "#7dba65", "#7c8790",
                                                         "#b76c45", "#39714d", "#d9b84e"]
                                    for (var t = 0; t < tileCenters.length; ++t) {
                                        var tileData = tileCenters[t].tile
                                        var tileCenter = tileCenters[t].center
                                        var texture = tileData.fog ? asset("fog") :
                                                      asset(Appearance.terrainTexture(tileData.resource, game.gameAppearanceMode,
                                                                                     game.mapLayout === 6 || game.mapLayout === 10 || game.mapLayout === 12))
                                        if (isImageLoaded(texture)) {
                                            var tileWidth = 173.2050807568 * scale
                                            var tileHeight = 200 * scale
                                            context.save()
                                            context.shadowColor = "rgba(0, 0, 0, 0.6)"
                                            context.shadowBlur = 7 * scale
                                            context.shadowOffsetY = 3 * scale
                                            context.drawImage(texture,
                                                              tileCenter.x - tileWidth / 2,
                                                              tileCenter.y - tileHeight / 2,
                                                              tileWidth, tileHeight)
                                            context.restore()
                                        } else {
                                            context.beginPath()
                                            for (var cornerIndex = 0; cornerIndex < polygonOrder.length; ++cornerIndex) {
                                                var orderedIndex = polygonOrder[cornerIndex]
                                                var tileVertex = tileData.vertices[orderedIndex]
                                                var tilePoint = points[keyFor(tileVertex.x, tileVertex.y)]
                                                if (cornerIndex === 0)
                                                    context.moveTo(tilePoint.x, tilePoint.y)
                                                else
                                                    context.lineTo(tilePoint.x, tilePoint.y)
                                            }
                                            context.closePath()
                                            context.fillStyle = tileData.fog ? "#88979b" :
                                                                Appearance.isWater(tileData.resource) ? Appearance.terrainColor(Appearance.terrainMode(tileData.resource, game.gameAppearanceMode, game.mapLayout === 6 || game.mapLayout === 10 || game.mapLayout === 12)) :
                                                                tileData.resource === 7 ? "#c39a38" :
                                                                (terrainColors[tileData.resource] || "#c59b57")
                                            context.fill()
                                            context.lineWidth = Math.max(1, 2 * scale)
                                            context.strokeStyle = Appearance.isWater(tileData.resource) ? "#477f8d" : "#d9c99a"
                                            context.stroke()
                                        }

                                        if (tileData.number > 0) {
                                            var numberImage = asset("number" + tileData.number)
                                            if (isImageLoaded(numberImage))
                                                context.drawImage(numberImage, tileCenter.x - 25 * scale,
                                                                  tileCenter.y - 25 * scale,
                                                                  50 * scale, 50 * scale)
                                        }
                                        if (tileData.resource === 7) {
                                            context.fillStyle = "#fff1ab"
                                            context.font = "bold " + Math.max(10, 28 * scale) + "px sans-serif"
                                            context.textAlign = "center"
                                            context.textBaseline = "middle"
                                            context.fillText("★", tileCenter.x, tileCenter.y - 42 * scale)
                                        }
                                        if (tileData.robber) {
                                            var robberImage = asset("robber")
                                            if (isImageLoaded(robberImage))
                                                context.drawImage(robberImage, tileCenter.x - 23 * scale,
                                                                  tileCenter.y - 53 * scale,
                                                                  46 * scale, 53 * scale)
                                        }
                                        if (tileData.pirate) {
                                            drawPirate(context, tileCenter.x, tileCenter.y, scale)
                                        }
                                        if ((game.phase === "chooseRaider" || game.phase === "devChooseRaider") &&
                                                (tileData.robber || tileData.pirate)) {
                                            context.beginPath()
                                            context.arc(tileCenter.x, tileCenter.y - (tileData.robber ? 26.5 * scale : 0),
                                                        Math.max(30, 45 * scale), 0, Math.PI * 2)
                                            context.strokeStyle = page.palette.highlightColor
                                            context.lineWidth = Math.max(2, 3 * scale)
                                            context.stroke()
                                        }
                                    }

                                    for (var h = 0; h < items.length; ++h) {
                                        var harbor = items[h]
                                        if (harbor.kind !== "harbor")
                                            continue
                                        var harborFirst = points[keyFor(harbor.endpoints[0].x,
                                                                        harbor.endpoints[0].y)]
                                        var harborSecond = points[keyFor(harbor.endpoints[1].x,
                                                                         harbor.endpoints[1].y)]
                                        if (!harborFirst || !harborSecond)
                                            continue
                                        var harborHex = boardPoint(harbor.x, harbor.y, scale)
                                        var edgeX = (harborFirst.x + harborSecond.x) / 2
                                        var edgeY = (harborFirst.y + harborSecond.y) / 2
                                        var dx = edgeX - harborHex.x
                                        var dy = edgeY - harborHex.y
                                        var distance = Math.sqrt(dx * dx + dy * dy)
                                        var harborX = edgeX + dx / distance * 48 * scale
                                        var harborY = edgeY + dy / distance * 48 * scale
                                        context.beginPath()
                                        context.moveTo(harborFirst.x, harborFirst.y)
                                        context.lineTo(harborX, harborY)
                                        context.lineTo(harborSecond.x, harborSecond.y)
                                        context.strokeStyle = "#e7c68b"
                                        context.lineWidth = Math.max(1, 3 * scale)
                                        context.stroke()
                                        context.beginPath()
                                        context.arc(harborX, harborY, 27 * scale, 0, Math.PI * 2)
                                        context.fillStyle = "#f2ddb0"
                                        context.fill()
                                        context.strokeStyle = "#74532b"
                                        context.lineWidth = Math.max(1, 3 * scale)
                                        context.stroke()
                                        if (harbor.resource > 0) {
                                            var harborIcon = asset(page.resourceIcons[harbor.resource - 1])
                                            if (isImageLoaded(harborIcon))
                                                context.drawImage(harborIcon, harborX - 18 * scale,
                                                                  harborY - 23 * scale, 36 * scale, 30 * scale)
                                        }
                                        context.fillStyle = "#302517"
                                        context.font = "bold " + Math.max(8, 18 * scale) + "px sans-serif"
                                        context.textAlign = "center"
                                        context.textBaseline = "middle"
                                        context.fillText(harbor.resource === 0 ? "3:1" : "2:1",
                                                         harborX, harborY + (harbor.resource === 0 ? 0 : 13 * scale))
                                    }

                                    for (var r = 0; r < items.length; ++r) {
                                        var road = items[r]
                                        if ((road.kind !== "road" && road.kind !== "ship") || road.owner <= 0)
                                            continue
                                        var first = road.endpoints[0]
                                        var second = road.endpoints[1]
                                        var from = points[keyFor(first.x, first.y)]
                                        var to = points[keyFor(second.x, second.y)]
                                        if (!from || !to)
                                            continue
                                        if (road.kind === "ship") {
                                            var angle = Math.atan2(to.y - from.y, to.x - from.x)
                                            var shipLength = Math.sqrt(Math.pow(to.x - from.x, 2) +
                                                                       Math.pow(to.y - from.y, 2))
                                            context.save()
                                            context.translate((from.x + to.x) / 2, (from.y + to.y) / 2)
                                            context.rotate(angle)
                                            context.scale(2 / 3, 2 / 3)
                                            if (road.routeMode !== 0) {
                                                Appearance.drawRoute(context, road.routeMode, shipLength,
                                                                     page.playerColors[road.owner - 1])
                                                context.restore()
                                                continue
                                            }
                                            context.beginPath()
                                            context.moveTo(-shipLength * 0.4, 0)
                                            context.lineTo(-shipLength * 0.25, shipLength * 0.16)
                                            context.lineTo(shipLength * 0.28, shipLength * 0.16)
                                            context.lineTo(shipLength * 0.4, 0)
                                            context.closePath()
                                            context.fillStyle = page.playerColors[road.owner - 1]
                                            context.fill()
                                            context.strokeStyle = "#33291e"
                                            context.lineWidth = Math.max(1, 2 * scale)
                                            context.stroke()
                                            context.beginPath()
                                            context.moveTo(-shipLength * 0.08, 0)
                                            context.lineTo(-shipLength * 0.08, -shipLength * 0.35)
                                            context.lineTo(shipLength * 0.2, 0)
                                            context.closePath()
                                            context.fillStyle = "#f4e3bf"
                                            context.fill()
                                            context.restore()
                                            continue
                                        }
                                        var roadImage = asset("road_" +
                                                              ["yellow", "red", "green", "blue"][road.owner - 1])
                                        if (isImageLoaded(roadImage)) {
                                            var roadLength = Math.sqrt(Math.pow(to.x - from.x, 2) +
                                                                       Math.pow(to.y - from.y, 2))
                                            context.save()
                                            context.translate((from.x + to.x) / 2,
                                                              (from.y + to.y) / 2)
                                            context.rotate(Math.atan2(to.y - from.y, to.x - from.x) -
                                                           Math.PI / 2)
                                            context.scale(2 / 3, 2 / 3)
                                            context.drawImage(roadImage, -roadLength * 0.21,
                                                              -roadLength / 2, roadLength * 0.42,
                                                              roadLength)
                                            context.restore()
                                        }
                                    }

                                    for (var b = 0; b < items.length; ++b) {
                                        var building = items[b]
                                        if (building.kind !== "village" && building.kind !== "city")
                                            continue
                                        if (building.owner <= 0)
                                            continue
                                        var buildingPoint = points[keyFor(building.x, building.y)]
                                        if (!buildingPoint)
                                            continue
                                        if (building.kind === "village") {
                                            var tentColor = page.playerColors[building.owner - 1]
                                            var tentScale = 1.1 * scale
                                            var tentWidth = 26 * tentScale
                                            var tentHeight = 30 * tentScale
                                            drawTent(context, buildingPoint.x - 10 * tentScale,
                                                     buildingPoint.y - 6 * tentScale,
                                                     tentWidth * 0.8, tentHeight * 0.8, tentColor, tentScale)
                                            drawTent(context, buildingPoint.x + 10 * tentScale,
                                                     buildingPoint.y - 6 * tentScale,
                                                     tentWidth * 0.8, tentHeight * 0.8, tentColor, tentScale)
                                            drawTent(context, buildingPoint.x, buildingPoint.y + 7 * tentScale,
                                                     tentWidth, tentHeight, tentColor, tentScale)
                                            continue
                                        }
                                        var playerColor = ["yellow", "red", "green", "blue"][building.owner - 1]
                                        var buildingImage = asset("house1_" + playerColor)
                                        if (!isImageLoaded(buildingImage))
                                            continue
                                        var buildingWidth = 42 * 1.3 * scale
                                        var buildingHeight = 34 * 1.3 * scale
                                        context.drawImage(buildingImage,
                                                          buildingPoint.x - buildingWidth / 2,
                                                          buildingPoint.y - buildingHeight / 2,
                                                          buildingWidth, buildingHeight)
                                    }

                                    for (var targetIndex = 0; targetIndex < game.placementTargets.length; ++targetIndex) {
                                        var target = game.placementTargets[targetIndex]
                                        var targetPoint
                                        if (game.selectedBuild === 3 || game.selectedBuild === 5) {
                                            for (var roadIndex = 0; roadIndex < items.length; ++roadIndex) {
                                                var candidateRoad = items[roadIndex]
                                                if ((candidateRoad.kind === "road" || candidateRoad.kind === "ship") &&
                                                        candidateRoad.x === target.x &&
                                                        candidateRoad.y === target.y) {
                                                    var targetFrom = points[keyFor(candidateRoad.endpoints[0].x,
                                                                                   candidateRoad.endpoints[0].y)]
                                                    var targetTo = points[keyFor(candidateRoad.endpoints[1].x,
                                                                                 candidateRoad.endpoints[1].y)]
                                                    targetPoint = {"x": (targetFrom.x + targetTo.x) / 2,
                                                                   "y": (targetFrom.y + targetTo.y) / 2}
                                                    break
                                                }
                                            }
                                        } else {
                                            targetPoint = points[keyFor(target.x, target.y)]
                                        }
                                        if (!targetPoint)
                                            continue
                                        context.beginPath()
                                        context.arc(targetPoint.x, targetPoint.y, 12 * scale, 0, Math.PI * 2)
                                        context.strokeStyle = "#b9f08a"
                                        context.lineWidth = 3 * scale
                                        context.stroke()
                                    }

                                    if (game.phase === "robber" || game.phase === "devRobber" ||
                                            game.phase === "pirate" || game.phase === "devPirate") {
                                        for (var robberIndex = 0; robberIndex < tileCenters.length; ++robberIndex) {
                                            if (tileCenters[robberIndex].tile.fog ||
                                                    tileCenters[robberIndex].tile.robber ||
                                                    tileCenters[robberIndex].tile.pirate ||
                                                    Appearance.isWater(tileCenters[robberIndex].tile.resource) !==
                                                    (game.phase === "pirate" || game.phase === "devPirate"))
                                                continue
                                            var robberCenter = tileCenters[robberIndex].center
                                            context.beginPath()
                                            context.arc(robberCenter.x, robberCenter.y, 30 * scale, 0, Math.PI * 2)
                                            context.strokeStyle = "#ffffff"
                                            context.lineWidth = 3 * scale
                                            context.stroke()
                                        }
                                    }
                                }

                            }

                            PinchArea {
                                anchors.fill: parent
                                property real initialZoom: 1
                                property real anchorX: 0
                                property real anchorY: 0

                                onPinchStarted: {
                                    initialZoom = boardViewport.zoom
                                    anchorX = (pinch.center.x - boardViewport.offsetX) / initialZoom
                                    anchorY = (pinch.center.y - boardViewport.offsetY) / initialZoom
                                    boardTouch.moved = true
                                }
                                onPinchUpdated: {
                                    boardViewport.zoomAt(initialZoom * pinch.scale, pinch.center.x, pinch.center.y,
                                                         anchorX, anchorY)
                                }

                                MouseArea {
                                    id: boardTouch
                                    objectName: "boardTouch"
                                    anchors.fill: parent
                                    preventStealing: true
                                    property real startX: 0
                                    property real startY: 0
                                    property real startOffsetX: 0
                                    property real startOffsetY: 0
                                    property bool moved: false

                                    onWheel: {
                                        if (wheel.angleDelta.y === 0 || tradeMenu.opened || scoresMenu.opened ||
                                                buildMenu.opened || turnActionMenu.opened || developmentMenu.opened) {
                                            wheel.accepted = false
                                            return
                                        }
                                        var zoom = boardViewport.zoom
                                        boardViewport.zoomAt(zoom * Math.pow(1.2, wheel.angleDelta.y / 120),
                                            wheel.x, wheel.y, (wheel.x - boardViewport.offsetX) / zoom,
                                            (wheel.y - boardViewport.offsetY) / zoom)
                                    }

                                    onPressed: {
                                        var atEdge = mapToItem(page, mouse.x, mouse.y).x <= Theme.dp(24)
                                        preventStealing = !atEdge
                                        if (atEdge) {
                                            mouse.accepted = false
                                            return
                                        }
                                        startX = mouse.x
                                        startY = mouse.y
                                        startOffsetX = boardViewport.offsetX
                                        startOffsetY = boardViewport.offsetY
                                        moved = false
                                    }
                                    onPositionChanged: {
                                        if (!pressed) return
                                        var dx = mouse.x - startX
                                        var dy = mouse.y - startY
                                        if (Math.abs(dx) + Math.abs(dy) > Theme.paddingSmall)
                                            moved = true
                                        if (moved && boardViewport.zoom > 1) {
                                            boardViewport.offsetX = startOffsetX + dx
                                            boardViewport.offsetY = startOffsetY + dy
                                            boardViewport.clampOffsets()
                                        }
                                    }
                                    onReleased: {
                                        if (!moved)
                                            game.tapBoard((mouse.x - boardViewport.offsetX) / boardViewport.zoom,
                                                          (mouse.y - boardViewport.offsetY) / boardViewport.zoom,
                                                          boardCanvas.width, boardCanvas.height)
                                    }
                                }
                            }

                            Item {
                                id: buildCursorAnchor
                                width: 1
                                height: 1
                            }

                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.RightButton
                                enabled: game.started && !game.leavingGame && buildButton.enabled
                                onClicked: {
                                    buildCursorAnchor.x = mouse.x
                                    buildCursorAnchor.y = mouse.y
                                    buildMenu.openForPlayer(buildCursorAnchor)
                                }
                            }

                            Item {
                                id: robberFrame
                                objectName: "robberFrame"
                                anchors.right: parent.right
                                anchors.bottom: game.seaMap ? pirateFrame.top : parent.bottom
                                anchors.margins: Theme.paddingMedium
                                width: pirateFrame.width
                                height: width
                                visible: !game.robberOnBoard

                                Rectangle {
                                    anchors.fill: parent
                                    radius: width / 2
                                    color: Theme.rgba(page.palette.overlayBackgroundColor, 0.85)
                                    border.width: Theme.dp(2)
                                    border.color: pirateFrame.choosing || game.phase === "robber" ||
                                                  game.phase === "devRobber"
                                                  ? page.palette.highlightColor : page.palette.secondaryColor
                                }
                                Image {
                                    anchors.centerIn: parent
                                    width: parent.width * 0.7
                                    height: width
                                    source: "qrc:/images/robber.png"
                                    fillMode: Image.PreserveAspectFit
                                }
                                MouseArea {
                                    objectName: "robberFrameTouch"
                                    anchors.fill: parent
                                    enabled: pirateFrame.choosing && !game.botTurn
                                    Accessible.name: "Выбрать разбойника"
                                    onClicked: game.chooseRaider(false)
                                }
                            }

                            Item {
                                id: pirateFrame
                                objectName: "pirateFrame"
                                readonly property bool choosing: game.phase === "chooseRaider" ||
                                                                 game.phase === "devChooseRaider"
                                readonly property bool moving: game.phase === "pirate" || game.phase === "devPirate"
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: Theme.paddingMedium
                                width: Theme.dp(64)
                                height: width
                                visible: game.seaMap && (!game.pirateOnBoard || moving)
                                Rectangle {
                                    anchors.fill: parent
                                    radius: width / 2
                                    color: Theme.rgba(page.palette.overlayBackgroundColor, 0.85)
                                    border.width: Theme.dp(2)
                                    border.color: pirateFrame.choosing || pirateFrame.moving
                                                  ? page.palette.highlightColor : page.palette.secondaryColor
                                }
                                Canvas {
                                    anchors.fill: parent
                                    opacity: game.pirateOnBoard ? 0.35 : 1
                                    onPaint: {
                                        var context = getContext("2d")
                                        context.clearRect(0, 0, width, height)
                                        boardCanvas.drawPirate(context, width / 2, height / 2, width / 64)
                                    }
                                    onWidthChanged: requestPaint()
                                    onHeightChanged: requestPaint()
                                }
                                MouseArea {
                                    objectName: "pirateFrameTouch"
                                    anchors.fill: parent
                                    enabled: !game.botTurn &&
                                        (pirateFrame.choosing && !game.pirateOnBoard ||
                                         pirateFrame.moving && game.pirateOnBoard)
                                    Accessible.name: pirateFrame.choosing ? "Выбрать пирата" : "Увести пирата с поля"
                                    onClicked: {
                                        if (pirateFrame.choosing)
                                            game.chooseRaider(true)
                                        else
                                            game.choosePirateFrame()
                                    }
                                }
                            }

                            Row {
                                objectName: "diceOverlay"
                                anchors.top: parent.top
                                anchors.right: parent.right
                                anchors.margins: Theme.paddingMedium
                                visible: game.lastRoll.length === 2
                                spacing: Theme.paddingSmall

                                Repeater {
                                    model: game.lastRoll
                                    delegate: Image {
                                        width: Theme.itemSizeSmall
                                        height: width
                                        source: "qrc:/images/dice" + modelData + ".png"
                                        fillMode: Image.PreserveAspectFit
                                    }
                                }
                            }

                            Image {
                                objectName: "playerPortraitOverlay"
                                anchors.left: parent.left
                                anchors.bottom: parent.bottom
                                anchors.margins: Theme.paddingMedium
                                visible: game.started && game.activePlayer > 0
                                height: Math.min(Theme.dp(280), parent.height * 0.52)
                                width: height * 0.501
                                source: game.activePlayer > 0
                                        ? Appearance.portrait(game.activePlayer, game.gameAppearanceMode, false) : ""
                                fillMode: Image.PreserveAspectFit
                                smooth: true
                            }
                            }

                        }
                    }
                }
            }

            Connections {
                target: game
                onStateChanged: {
                    boardCanvas.requestPaint()
                }
                onAppearanceChanged: boardCanvas.requestPaint()
                onGameAppearanceChanged: boardCanvas.requestPaint()
            }
                Item {
                    id: actionBarContainer
                    anchors.top: parent.top
                    width: parent.width
                    height: actionBar.height
                    visible: game.started

                Aurora.AppBar {
                    id: actionBar
                    objectName: "gameAppBar"
                    width: parent.width
                    background: true
                    headerText: Appearance.mapName(game.mapLayout, game.gameAppearanceMode, game.customMapName)
                    minimumHeaderWidth: Theme.dp(60)
                    readonly property real actionWidth: width < Theme.dp(420) ? Theme.dp(36) :
                                                        width < Theme.dp(560) ? Theme.dp(44) : Theme.dp(72)
                    readonly property real compactScoresWidth: Math.max(Theme.dp(56),
                        application.playerScores.length * Theme.dp(width < Theme.dp(420) ? 15 : 28))
                    readonly property real largeStatSlot: Theme.dp(96)
                    readonly property real largeStatsWidth: (5 + application.playerScores.length) * largeStatSlot +
                                                            2 * Theme.paddingSmall
                    // Doubled icon+number side by side only when it fits next to icon-only actions.
                    readonly property bool largeStats: width >= largeStatsWidth + 3 * Theme.dp(56) + minimumHeaderWidth +
                                                       2 * Theme.horizontalPageMargin
                    readonly property bool showActionLabels: width >=
                        (buildButton.visible ? buildButton.labeledWidth : 0) +
                        cardsButton.labeledWidth +
                        nextTurnButton.labeledWidth +
                        (largeStats ? largeStatsWidth
                                    : scoresButton.preferredWidth + Theme.dp(360)) +
                        2 * Theme.horizontalPageMargin + minimumHeaderWidth
                    readonly property real actionsWidth: (buildButton.visible ? buildButton.preferredWidth : 0) +
                        cardsButton.preferredWidth + nextTurnButton.preferredWidth

                    Aurora.AppBarSpacer {}

                    Aurora.AppBarButton {
                        id: resourcesButton
                        objectName: "resourcesButton"
                        preferredWidth: actionBar.largeStats
                            ? 5 * actionBar.largeStatSlot + 2 * Theme.paddingSmall
                            : Math.max(5 * Theme.dp(16) + 2 * Theme.paddingSmall,
                                       Math.min(Theme.dp(360),
                                                actionBar.width - actionBar.actionsWidth
                                                - scoresButton.preferredWidth
                                                - actionBar.minimumHeaderWidth
                                                - 2 * Theme.horizontalPageMargin))
                        context: "Ресурсы и торговля"
                        Accessible.name: {
                            var counts = []
                            for (var i = 0; i < game.resources.length; ++i)
                                counts.push(game.resources[i].name + ": " + game.resources[i].count)
                            return context + ". " + counts.join(", ")
                        }
                        onClicked: {
                            tradeMenu.resetOffer()
                            tradeMenu.playerAtOpen = game.activePlayer
                            tradeMenu.open(resourcesButton)
                        }

                        Row {
                            objectName: "appBarResources"
                            anchors.centerIn: parent
                            width: parent.width - 2 * Theme.paddingSmall
                            Repeater {
                                model: game.resources
                                delegate: Item {
                                    width: parent.width / 5
                                    height: resourcesButton.height
                                    Grid {
                                        anchors.centerIn: parent
                                        columns: actionBar.largeStats ? 2 : 1
                                        spacing: actionBar.largeStats ? Theme.dp(6) : Theme.dp(2)
                                        horizontalItemAlignment: Grid.AlignHCenter
                                        verticalItemAlignment: Grid.AlignVCenter
                                        Image {
                                            objectName: "resourceIcon" + modelData.id
                                            width: actionBar.largeStats ? Theme.dp(52)
                                                   : Math.min(Theme.dp(26), resourcesButton.width / 5 - Theme.dp(2))
                                            height: width
                                            source: "qrc:/images/" +
                                                    page.resourceIcons[modelData.id - 1] + ".png"
                                            fillMode: Image.PreserveAspectFit
                                        }
                                        Label {
                                            objectName: "resourceCount" + modelData.id
                                            width: actionBar.largeStats ? implicitWidth
                                                   : resourcesButton.width / 5 - Theme.dp(2)
                                            horizontalAlignment: Text.AlignHCenter
                                            text: modelData.count
                                            font.pixelSize: actionBar.largeStats ? Theme.dp(32) : Theme.dp(16)
                                            font.bold: true
                                            fontSizeMode: Text.HorizontalFit
                                            minimumPixelSize: Theme.dp(12)
                                            color: Qt.lighter(page.resourceColors[modelData.id - 1], 1.35)
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Aurora.AppBarButton {
                        id: buildButton
                        objectName: "openBuildButton"
                        readonly property real labeledWidth: Theme.dp(40) + buildCaption.implicitWidth +
                                                             2 * Theme.paddingSmall
                        preferredWidth: actionBar.showActionLabels ? labeledWidth : actionBar.actionWidth
                        context: actionBar.showActionLabels ? "" :
                                 "Строительство и действия хода. " + application.displayStatus
                        Accessible.name: "Строительство и действия хода. " + application.displayStatus
                        enabled: !game.botTurn && (game.phase === "actions" || game.phase === "freeRoutes")
                        onClicked: buildMenu.openForPlayer(buildButton)
                        Row {
                            anchors.centerIn: parent
                            spacing: Theme.dp(8)
                            opacity: buildButton.enabled ? 1 : Theme.opacityLow
                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.dp(32)
                                height: width
                                source: "qrc:/images/action-build.svg"
                                color: buildButton.down ? buildButton.highlightColor : buildButton.color
                            }
                            Label {
                                id: buildCaption
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Строительство"
                                visible: actionBar.showActionLabels
                                font.pixelSize: Theme.fontSizeSmall
                                color: buildButton.down ? buildButton.highlightColor : buildButton.color
                            }
                        }
                    }
                    Aurora.AppBarButton {
                        id: cardsButton
                        objectName: "developmentCardsButton"
                        readonly property real labeledWidth: Theme.dp(40) + cardsCaption.implicitWidth +
                                                             2 * Theme.paddingSmall
                        preferredWidth: actionBar.showActionLabels ? labeledWidth : actionBar.actionWidth
                        context: actionBar.showActionLabels ? "" : "Карты развития"
                        Accessible.name: "Карты развития"
                        enabled: game.phase === "actions" && !game.botTurn
                        onClicked: {
                            developmentMenu.selectingMonopoly = false
                            developmentMenu.playerAtOpen = game.activePlayer
                            developmentMenu.open(cardsButton)
                        }
                        Row {
                            anchors.centerIn: parent
                            spacing: Theme.dp(8)
                            opacity: cardsButton.enabled ? 1 : Theme.opacityLow
                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.dp(32)
                                height: width
                                source: "qrc:/images/action-cards.svg"
                                color: cardsButton.down ? cardsButton.highlightColor : cardsButton.color
                            }
                            Label {
                                id: cardsCaption
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Карты развития"
                                visible: actionBar.showActionLabels
                                font.pixelSize: Theme.fontSizeSmall
                                color: cardsButton.down ? cardsButton.highlightColor : cardsButton.color
                            }
                        }
                    }
                    Aurora.AppBarButton {
                        id: scoresButton
                        objectName: "scoresButton"
                        preferredWidth: actionBar.largeStats
                            ? application.playerScores.length * actionBar.largeStatSlot
                            : actionBar.compactScoresWidth
                        context: "Очки игроков и их источники"
                        Accessible.name: {
                            var points = []
                            for (var i = 0; i < application.playerScores.length; ++i)
                                points.push(application.playerScores[i].name + ": " + application.playerScores[i].points)
                            return context + ". " + points.join(", ")
                        }
                        onClicked: {
                            scoresMenu.selectedPlayer = 0
                            scoresMenu.open(scoresButton)
                        }
                        Row {
                            objectName: "appBarScores"
                            anchors.centerIn: parent
                            width: parent.width
                            Repeater {
                                model: application.playerScores
                                delegate: Item {
                                    width: parent.width / application.playerScores.length
                                    height: scoresButton.height
                                    Grid {
                                        anchors.centerIn: parent
                                        columns: actionBar.largeStats ? 2 : 1
                                        spacing: actionBar.largeStats ? Theme.dp(6) : Theme.dp(2)
                                        horizontalItemAlignment: Grid.AlignHCenter
                                        verticalItemAlignment: Grid.AlignVCenter
                                        Rectangle {
                                            objectName: "scorePortrait" + modelData.player
                                            width: actionBar.largeStats ? Theme.dp(52)
                                                   : Math.min(scoresButton.width / application.playerScores.length - Theme.dp(2),
                                                              Theme.dp(26))
                                            height: width
                                            color: page.playerColors[modelData.player - 1]
                                            radius: actionBar.largeStats ? Theme.dp(6) : Theme.dp(3)
                                            Image {
                                                objectName: "scorePortraitImage" + modelData.player
                                                anchors.fill: parent
                                                anchors.margins: modelData.active ? Theme.dp(2) : Theme.dp(1)
                                                source: Appearance.portrait(modelData.player, game.gameAppearanceMode, false)
                                                fillMode: Image.PreserveAspectCrop
                                            }
                                        }
                                        Label {
                                            objectName: "scorePoints" + modelData.player
                                            width: actionBar.largeStats ? implicitWidth
                                                   : scoresButton.width / application.playerScores.length
                                            horizontalAlignment: Text.AlignHCenter
                                            text: modelData.points
                                            font.pixelSize: actionBar.largeStats ? Theme.dp(32) : Theme.dp(16)
                                            fontSizeMode: Text.HorizontalFit
                                            minimumPixelSize: Theme.dp(12)
                                            font.bold: modelData.active
                                            color: page.playerColors[modelData.player - 1]
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Aurora.AppBarButton {
                        id: nextTurnButton
                        objectName: "endTurnButton"
                        readonly property string actionText: {
                            if (game.botTurn) return "Взять управление"
                            switch (game.phase) {
                            case "setupVillage": return "Построить " + Appearance.village(game.gameAppearanceMode)
                            case "setupRoad": return game.seaMap ? "Выбрать" : "Построить дорогу"
                            case "roll": return "Бросаем кубики"
                            case "actions": return "Следующий ход"
                            case "chooseRaider":
                            case "devChooseRaider": return "Переместить"
                            case "robber":
                            case "devRobber": return "Разбойник"
                            case "pirate":
                            case "devPirate": return "Пират"
                            case "chooseVictim": return "Ограбить"
                            case "gold": return "Получить за золото"
                            case "discard": return "Сбросить ресурс"
                            case "freeRoutes": return "Завершить"
                            case "moveShipFrom":
                            case "moveShipTo": return "Отменить"
                            case "finished": return "Выбрать карту"
                            default: return application.displayStatus
                            }
                        }
                        readonly property string actionIcon: {
                            if (game.botTurn) return "qrc:/images/player-human.svg"
                            switch (game.phase) {
                            case "actions": return "qrc:/images/action-next.svg"
                            case "setupVillage":
                            case "setupRoad":
                            case "freeRoutes": return "qrc:/images/action-build.svg"
                            case "chooseRaider":
                            case "devChooseRaider":
                            case "robber":
                            case "devRobber":
                            case "chooseVictim": return "qrc:/images/action-robber.svg"
                            case "pirate":
                            case "devPirate":
                            case "moveShipFrom":
                            case "moveShipTo": return "qrc:/images/action-pirate.svg"
                            case "gold":
                            case "discard": return "qrc:/images/action-trade.svg"
                            case "finished": return "qrc:/images/action-exit.svg"
                            default: return "qrc:/images/action-dice.svg"
                            }
                        }
                        readonly property real labeledWidth: Theme.dp(40) + nextCaption.implicitWidth +
                                                             2 * Theme.paddingSmall
                        preferredWidth: actionBar.showActionLabels ? labeledWidth : actionBar.actionWidth
                        enabled: game.botTurn || game.phase !== "roll"
                        context: actionBar.showActionLabels ? "" : actionText
                        Accessible.name: actionText
                        onClicked: {
                            if (game.botTurn) game.takeControl()
                            else if (game.phase === "actions") game.endTurn()
                            else if (game.phase === "gold" || game.phase === "discard") {
                                tradeMenu.resetOffer()
                                tradeMenu.playerAtOpen = game.activePlayer
                                tradeMenu.open(nextTurnButton)
                            } else if (game.phase === "freeRoutes") game.finishFreeRoutes()
                            else if (game.phase === "moveShipFrom" || game.phase === "moveShipTo") game.cancelShipMove()
                            else if (game.phase === "finished") game.returnToMenu()
                            else {
                                turnActionMenu.playerAtOpen = game.activePlayer
                                turnActionMenu.phaseAtOpen = game.phase
                                turnActionMenu.open(nextTurnButton)
                            }
                        }
                        Row {
                            anchors.centerIn: parent
                            spacing: Theme.dp(8)
                            opacity: nextTurnButton.enabled ? 1 : Theme.opacityLow
                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.dp(32)
                                height: width
                                source: nextTurnButton.actionIcon
                                color: nextTurnButton.down ? nextTurnButton.highlightColor : nextTurnButton.color
                            }
                            Label {
                                id: nextCaption
                                anchors.verticalCenter: parent.verticalCenter
                                text: nextTurnButton.actionText
                                visible: actionBar.showActionLabels
                                font.pixelSize: Theme.fontSizeSmall
                                color: nextTurnButton.down ? nextTurnButton.highlightColor : nextTurnButton.color
                            }
                        }
                    }
                }
                }
                }
            }

            Timer {
                id: tradeConfirmation
                property int partner
                interval: 0
                // Updating the offer removes menu delegates; let the tap handler finish first.
                onTriggered: {
                    if (tradeMenu.submitted)
                        tradeMenu.completeExchange(partner)
                }
            }

            Timer {
                id: resourceChoice
                property int resource
                property int player
                property string phase
                interval: 0
                onTriggered: {
                    if (game.activePlayer !== player || game.phase !== phase || game.botTurn)
                        return
                    if (phase === "gold") game.chooseGold(resource)
                    else if (phase === "discard") game.discard(resource)
                }
            }

            FitPopupMenu {
                id: tradeMenu
                objectName: "tradeMenu"
                viewportItem: page
                targetMenuHeight: Theme.dp(360)
                onClosed: tradeConfirmation.stop()
                property int playerAtOpen: 0
                property var amounts: [0, 0, 0, 0, 0]
                property bool offerChecked: false
                property bool submitted: false
                property var options: ({})
                property string message: ""
                readonly property bool choosingResource: game.phase === "gold" || game.phase === "discard"
                readonly property bool canTrade: game.phase === "actions" && !game.botTurn
                readonly property bool hasOffer: {
                    var giving = false
                    var receiving = false
                    for (var i = 0; i < amounts.length; ++i) {
                        giving = giving || amounts[i] < 0
                        receiving = receiving || amounts[i] > 0
                    }
                    return giving && receiving
                }
                preferredWidth: Math.min(page.width - 2 * Theme.horizontalPageMargin, Theme.dp(480))
                contentWidth: preferredWidth
                menuHeaderText: choosingResource ? application.displayStatus : canTrade ? "" :
                            "Торговля доступна в свой ход после броска"
                function resetOffer() {
                    tradeConfirmation.stop()
                    amounts = [0, 0, 0, 0, 0]
                    offerChecked = false
                    submitted = false
                    options = ({})
                    message = ""
                }
                function adjust(resource, change) {
                    if (!canTrade) return
                    var next = amounts.slice(0)
                    next[resource] = Math.max(-game.resources[resource].count,
                                             Math.min(2147483647, next[resource] + change))
                    if (next[resource] === amounts[resource]) return
                    tradeConfirmation.stop()
                    amounts = next
                    offerChecked = false
                    submitted = false
                    message = ""
                }
                function submitOffer() {
                    offerChecked = true
                    options = game.tradeOptions(amounts)
                    message = options.error || ""
                    submitted = options.valid
                }
                function confirmExchange(partner) {
                    tradeConfirmation.partner = partner
                    tradeConfirmation.restart()
                }
                function completeExchange(partner) {
                    var offer = amounts.slice(0)
                    var player = playerAtOpen
                    resetOffer()
                    if (game.exchange(offer, partner, player)) {
                        close()
                    } else {
                        amounts = offer
                        submitOffer()
                        message = application.displayStatus
                    }
                }

                Row {
                    objectName: "tradeColumns"
                    width: parent.width - 2 * Theme.paddingSmall
                    x: Theme.paddingSmall
                    visible: !tradeMenu.choosingResource
                    Repeater {
                        model: game.resources
                        delegate: Column {
                            readonly property int resourceIndex: modelData.id - 1
                            width: parent.width / 5
                            spacing: Theme.paddingSmall
                            Image {
                                width: Math.min(Theme.dp(28), parent.width * 0.5)
                                height: width
                                anchors.horizontalCenter: parent.horizontalCenter
                                source: "qrc:/images/" + page.resourceIcons[modelData.id - 1] + ".png"
                                fillMode: Image.PreserveAspectFit
                            }
                            Label {
                                objectName: "tradeAmount" + modelData.id
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: tradeMenu.amounts[resourceIndex] > 0
                                      ? "+" + tradeMenu.amounts[resourceIndex] : tradeMenu.amounts[resourceIndex]
                                color: Qt.lighter(page.resourceColors[resourceIndex], 1.35)
                                font.pixelSize: Theme.fontSizeMedium
                                font.bold: true
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: Theme.dp(12)
                            }
                            Button {
                                objectName: "tradePlus" + modelData.id
                                width: parent.width - Theme.paddingSmall
                                implicitHeight: Theme.dp(48)
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "+"
                                enabled: tradeMenu.canTrade && tradeMenu.amounts[resourceIndex] < 2147483647
                                Accessible.name: "Получить: " + modelData.name
                                onClicked: tradeMenu.adjust(resourceIndex, 1)
                            }
                            Button {
                                objectName: "tradeMinus" + modelData.id
                                width: parent.width - Theme.paddingSmall
                                implicitHeight: Theme.dp(48)
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "−"
                                enabled: tradeMenu.canTrade &&
                                         tradeMenu.amounts[resourceIndex] > -modelData.count
                                Accessible.name: "Отдать: " + modelData.name
                                onClicked: tradeMenu.adjust(resourceIndex, -1)
                            }
                            Label {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData.tradeRate + ":1"
                                font.pixelSize: Theme.fontSizeExtraSmall
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: Theme.dp(10)
                            }
                        }
                    }
                }

                Button {
                    objectName: "submitTradeButton"
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width - 2 * Theme.paddingMedium
                    visible: !tradeMenu.choosingResource && !tradeMenu.offerChecked
                    enabled: tradeMenu.canTrade && tradeMenu.hasOffer
                    text: "Поменять"
                    onClicked: tradeMenu.submitOffer()
                }
                Label {
                    width: parent.width - 2 * Theme.paddingMedium
                    x: Theme.paddingMedium
                    visible: tradeMenu.message.length > 0
                    text: tradeMenu.message
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
                Label {
                    width: parent.width - 2 * Theme.paddingMedium
                    x: Theme.paddingMedium
                    visible: tradeMenu.submitted && game.botCount > 0 && tradeMenu.options.agreeingBots === 0
                    text: "Нет ботов, согласных на этот обмен."
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
                Repeater {
                    model: tradeMenu.submitted ? tradeMenu.options.players : []
                    delegate: Aurora.PopupMenuItem {
                        id: tradePartner
                        objectName: "tradePartner" + modelData.player
                        text: game.playerNames[modelData.player - 1] +
                              (modelData.bot ? " согласен — обменять" : ": принять обмен")
                        hint: modelData.accepts ? modelData.bot ? "Выполнить предложенный обмен" :
                                                     "Подтверждает " + game.playerNames[modelData.player - 1] :
                                                     "У игрока недостаточно ресурсов"
                        icon.source: modelData.bot ? Appearance.portrait(modelData.player, game.gameAppearanceMode, true)
                                                   : "qrc:/images/player-human.svg"
                        icon.visible: !modelData.bot
                        Image {
                            objectName: "tradePortrait" + modelData.player
                            parent: tradePartner.icon.parent
                            anchors.centerIn: parent
                            width: tradePartner.icon.width
                            height: tradePartner.icon.height
                            visible: modelData.bot
                            source: modelData.bot ? Appearance.portrait(modelData.player, game.gameAppearanceMode, true) : ""
                            fillMode: Image.PreserveAspectFit
                        }
                        enabled: modelData.accepts
                        closeOnClick: false
                        onClicked: tradeMenu.confirmExchange(modelData.player)
                    }
                }
                Aurora.PopupMenuItem {
                    objectName: "bankTradeButton"
                    visible: tradeMenu.submitted
                    enabled: !!tradeMenu.options.bankAllowed
                    text: tradeMenu.options.bankText || ""
                    hint: tradeMenu.options.bankHint || ""
                    closeOnClick: false
                    onClicked: tradeMenu.confirmExchange(0)
                }

                Repeater {
                    model: tradeMenu.choosingResource ? game.resources : []
                    delegate: Aurora.PopupMenuItem {
                        objectName: "tradeResource" + modelData.id
                        text: (game.phase === "gold" ? "Получить: " : "Сбросить: ") + modelData.name
                        hint: "В наличии: " + modelData.count
                        icon.source: "qrc:/images/" + page.resourceIcons[modelData.id - 1] + ".png"
                        enabled: !game.botTurn && (game.phase === "gold" || modelData.count > 0)
                        closeOnClick: false
                        onClicked: {
                            resourceChoice.resource = modelData.id
                            resourceChoice.player = game.activePlayer
                            resourceChoice.phase = game.phase
                            resourceChoice.restart()
                        }
                    }
                }
            }

            FitPopupMenu {
                id: scoresMenu
                objectName: "scoresMenu"
                viewportItem: page
                targetMenuHeight: Theme.dp(340)
                property int selectedPlayer: 0
                readonly property var score: selectedPlayer > 0 && application.playerScores.length >= selectedPlayer
                                             ? application.playerScores[selectedPlayer - 1] : null
                function playerLabel(player) {
                    if (player.bot) return player.name + " (бот)"
                    if (player.active || game.playerCount - game.botCount === 1) return player.name + " (вы)"
                    return player.name
                }
                menuHeaderText: score ? playerLabel(score) +
                                   ": " + score.points + " очк." : "Статистика"
                Repeater {
                    model: application.playerScores
                    delegate: Aurora.PopupMenuItem {
                        objectName: "playerScore" + modelData.player
                        visible: !scoresMenu.score
                        text: scoresMenu.playerLabel(modelData) +
                              ": " + modelData.points + " очк."
                        hint: modelData.active ? "Сейчас ходит · Показать источники" : "Показать источники"
                        closeOnClick: false
                        onClicked: scoresMenu.selectedPlayer = modelData.player
                    }
                }
                Repeater {
                    model: scoresMenu.score ? [
                        { name: Appearance.villages(game.gameAppearanceMode), points: scoresMenu.score.villages,
                          detail: scoresMenu.score.villages + " × 1 очк." },
                        { name: "Города", points: scoresMenu.score.cities * 2,
                          detail: scoresMenu.score.cities + " × 2 очк. (вместо " + Appearance.villagesGenitive(game.gameAppearanceMode) + ")" },
                        { name: "Победные карты", points: scoresMenu.score.victoryCards,
                          detail: "Только уже разыгранные карты" },
                        { name: "Длиннейший путь", points: scoresMenu.score.longestRoute,
                          detail: "Бонус владельцу самого длинного маршрута" },
                        { name: "Самая большая армия", points: scoresMenu.score.largestArmy,
                          detail: "Бонус за разыгранных рыцарей" }
                    ] : []
                    delegate: Aurora.PopupMenuItem {
                        text: modelData.name + ": " + modelData.points + " очк."
                        hint: modelData.detail
                        closeOnClick: false
                    }
                }
                Aurora.PopupMenuItem {
                    visible: !!scoresMenu.score
                    text: "Другие игроки"
                    closeOnClick: false
                    onClicked: scoresMenu.selectedPlayer = 0
                }
            }

            FitPopupMenu {
                id: buildMenu
                objectName: "buildMenu"
                viewportItem: page
                targetMenuHeight: Theme.dp(400)
                property int playerAtOpen: 0
                function openForPlayer(anchor) {
                    playerAtOpen = game.activePlayer
                    open(anchor)
                }
                preferredWidth: Math.min(page.width - 2 * Theme.horizontalPageMargin, Theme.dp(480))
                contentWidth: preferredWidth
                readonly property bool building: game.phase === "actions" || game.phase === "freeRoutes"
                menuHeaderText: game.status.indexOf("Выпало") === 0 ? "" : application.displayStatus
                Aurora.PopupMenuItem {
                    objectName: "buildRoadButton"
                    visible: buildMenu.building
                    enabled: !game.botTurn && game.affordableBuilds[3]
                    text: "Строить дорогу"
                    hint: game.phase === "freeRoutes" ? "Бесплатно" : "1 дерево + 1 кирпич"
                    onClicked: game.selectBuild(3)
                }
                Aurora.PopupMenuItem {
                    objectName: "buildShipButton"
                    visible: buildMenu.building && game.seaMap
                    enabled: !game.botTurn && game.affordableBuilds[5]
                    text: "Построить транспорт"
                    hint: game.phase === "freeRoutes" ? "Бесплатно" : "1 дерево + 1 овца"
                    onClicked: game.selectBuild(5)
                }
                Aurora.PopupMenuItem {
                    objectName: "buildVillageButton"
                    visible: buildMenu.building && game.phase === "actions"
                    enabled: !game.botTurn && game.affordableBuilds[1]
                    text: "Построить " + Appearance.village(game.gameAppearanceMode)
                    hint: "По 1: дерево, кирпич, овца, пшеница"
                    onClicked: game.selectBuild(1)
                }
                Aurora.PopupMenuItem {
                    objectName: "buildCityButton"
                    visible: buildMenu.building && game.phase === "actions"
                    enabled: !game.botTurn && game.affordableBuilds[2]
                    text: "Улучшить до города"
                    hint: "3 руды + 2 пшеницы"
                    onClicked: game.selectBuild(2)
                }
                Aurora.PopupMenuItem {
                    visible: buildMenu.building && game.seaMap && game.phase === "actions"
                    enabled: !game.botTurn
                    text: "Перенести транспорт"
                    onClicked: game.selectShipMove()
                }
            }

            Timer {
                id: victimChoice
                property int victim
                property int player
                interval: 0
                onTriggered: {
                    if (game.phase === "chooseVictim" && game.activePlayer === player && !game.botTurn)
                        game.chooseVictim(victim)
                }
            }

            Timer {
                id: turnChoice
                property int player
                property string phase
                property bool pirate
                property bool setupRoute
                interval: 0
                onTriggered: {
                    if (game.activePlayer !== player || game.phase !== phase || game.botTurn)
                        return
                    if (setupRoute) game.chooseSetupRoute(pirate)
                    else game.chooseRaider(pirate)
                }
            }

            FitPopupMenu {
                id: turnActionMenu
                objectName: "turnActionMenu"
                viewportItem: page
                targetMenuHeight: Theme.dp(168)
                property int playerAtOpen: 0
                property string phaseAtOpen: ""
                menuHeaderText: ""
                function choose(pirate, setupRoute) {
                    turnChoice.player = game.activePlayer
                    turnChoice.phase = game.phase
                    turnChoice.pirate = pirate
                    turnChoice.setupRoute = setupRoute
                    turnChoice.restart()
                }
                Aurora.PopupMenuItem {
                    objectName: "chooseRobberAction"
                    visible: game.phase === "chooseRaider" || game.phase === "devChooseRaider"
                    text: "Переместить разбойника"
                    onClicked: turnActionMenu.choose(false, false)
                }
                Aurora.PopupMenuItem {
                    objectName: "choosePirateAction"
                    visible: game.phase === "chooseRaider" || game.phase === "devChooseRaider"
                    text: "Переместить пирата"
                    onClicked: turnActionMenu.choose(true, false)
                }
                Repeater {
                    model: game.raiderVictims
                    delegate: Aurora.PopupMenuItem {
                        objectName: "robPlayer" + modelData
                        enabled: !game.botTurn
                        text: "Ограбить: " + game.playerNames[modelData - 1]
                        onClicked: {
                            victimChoice.victim = modelData
                            victimChoice.player = game.activePlayer
                            victimChoice.restart()
                        }
                    }
                }
                Aurora.PopupMenuItem {
                    objectName: "setupRoadAction"
                    visible: game.seaMap && game.phase === "setupRoad"
                    enabled: !game.botTurn
                    text: "Дорога"
                    onClicked: turnActionMenu.choose(false, true)
                }
                Aurora.PopupMenuItem {
                    objectName: "setupShipAction"
                    visible: game.seaMap && game.phase === "setupRoad"
                    enabled: !game.botTurn
                    text: "Транспорт"
                    onClicked: turnActionMenu.choose(true, true)
                }
                Aurora.PopupMenuItem {
                    visible: game.phase === "setupVillage" || (game.phase === "setupRoad" && !game.seaMap) ||
                             game.phase === "robber" || game.phase === "devRobber" ||
                             game.phase === "pirate" || game.phase === "devPirate"
                    enabled: false
                    text: application.displayStatus
                }
            }

            FitPopupMenu {
                id: developmentMenu
                objectName: "developmentMenu"
                viewportItem: page
                targetMenuHeight: Theme.dp(240)
                property int playerAtOpen: 0
                property bool selectingMonopoly: false
                menuHeaderText: selectingMonopoly ? "Монополия: выберите ресурс" : ""
                Aurora.PopupMenuItem {
                    objectName: "buyDevelopmentButton"
                    visible: !developmentMenu.selectingMonopoly
                    enabled: game.phase === "actions" && !game.botTurn && game.affordableBuilds[4]
                    text: "Купить карту"
                    hint: "1 овца + 1 руда + 1 пшеница"
                    onClicked: game.buyDevelopmentCard()
                }
                Repeater {
                    model: game.developmentCards
                    delegate: Aurora.PopupMenuItem {
                        objectName: "playCard" + modelData.id
                        visible: !developmentMenu.selectingMonopoly
                        enabled: game.phase === "actions" && !game.botTurn
                        text: "Сыграть «" + modelData.name + "» × " + modelData.count
                        closeOnClick: false
                        onClicked: {
                            if (modelData.id === 4) {
                                developmentMenu.selectingMonopoly = true
                            } else {
                                developmentMenu.close()
                                game.playDevelopmentCard(modelData.id, -1)
                            }
                        }
                    }
                }
                Repeater {
                    model: game.resources
                    delegate: Aurora.PopupMenuItem {
                        objectName: "monopolyResource" + modelData.id
                        visible: developmentMenu.selectingMonopoly
                        enabled: !game.botTurn && game.phase === "actions"
                        text: modelData.name
                        onClicked: game.playDevelopmentCard(4, modelData.id)
                    }
                }
                Aurora.PopupMenuItem {
                    visible: developmentMenu.selectingMonopoly
                    text: "Назад к картам"
                    closeOnClick: false
                    onClicked: developmentMenu.selectingMonopoly = false
                }
            }

            Connections {
                target: game
                onStateChanged: {
                    if (!game.started || (!tradeMenu.canTrade && !tradeMenu.choosingResource) || game.botTurn ||
                            game.activePlayer !== tradeMenu.playerAtOpen)
                        tradeMenu.close()
                    else if (tradeMenu.submitted)
                        tradeMenu.submitOffer()
                    if (!game.started || game.activePlayer !== buildMenu.playerAtOpen)
                        buildMenu.close()
                    if (!game.started || game.botTurn || game.activePlayer !== turnActionMenu.playerAtOpen ||
                            game.phase !== turnActionMenu.phaseAtOpen)
                        turnActionMenu.close()
                    if (!game.started || game.botTurn || game.phase !== "actions" ||
                            game.activePlayer !== developmentMenu.playerAtOpen)
                        developmentMenu.close()
                    if (!game.started) {
                        scoresMenu.close()
                    }
                }
            }

        }
    }
}
