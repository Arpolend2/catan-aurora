import QtQuick 2.0
import Sailfish.Silica 1.0
import "Appearance.js" as Appearance

CoverBackground {
    id: cover

    property var gameBridge
    property int menuPlayers: 2
    property int menuBots: 0
    property string menuMapName: ""
    property string menuLayoutName: ""
    property bool menuCanStart: false
    signal startRequested()
    signal resumeRequested()
    property bool editorMode: false
    readonly property var editorTiles: editorMode && gameBridge ? gameBridge.mapEditor.tiles : []
    readonly property var editorHarbors: editorMode && gameBridge ? gameBridge.mapEditor.coastalEdges : []
    readonly     property var editorColors: ["#c59b57", "#7dba65", "#7c8790", "#b76c45",
                                         "#39714d", "#d9b84e", "#326779", "#e4bd42", "#8095a1",
                                         "#d9b876", "#a8bab3", "#d9b876"]
    property bool landscape: width > height
    property bool hasGame: gameBridge && gameBridge.started
    property var playerResources: hasGame ? gameBridge.resources : []
    property var resourceIcons: ["sheep", "stone", "clay", "wood", "wheat"]
    onEditorModeChanged: {
        if (boardCanvas) boardCanvas.requestPaint()
        if (seaCanvas) seaCanvas.requestPaint()
    }
    onEditorTilesChanged: if (boardCanvas) boardCanvas.requestPaint()
    onEditorHarborsChanged: if (boardCanvas) boardCanvas.requestPaint()

    Rectangle {
        objectName: "coverMenuBackground"
        anchors.fill: parent
        visible: !cover.hasGame && !cover.editorMode
        color: Theme.colorScheme === Theme.DarkOnLight ? "#ffffff" : "#000000"
    }

    Canvas {
        id: seaCanvas
        anchors.fill: parent
        visible: cover.hasGame || cover.editorMode

        onPaint: {
            var context = getContext("2d")
            var sea = context.createLinearGradient(0, 0, width, height)
            var colors = Appearance.background(cover.gameBridge ? (cover.editorMode ? cover.gameBridge.appearanceMode : cover.gameBridge.gameAppearanceMode) : 0)
            sea.addColorStop(0, colors[0])
            sea.addColorStop(0.55, colors[1])
            sea.addColorStop(1, colors[2])
            context.fillStyle = cover.editorMode && (!cover.gameBridge || cover.gameBridge.appearanceMode === 0) ? "#172c36" : sea
            context.fillRect(0, 0, width, height)

        }

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
    }

    Item {
        id: boardArea
        objectName: "coverBoardArea"
        width: cover.editorMode || !cover.landscape ? cover.width : cover.width * 0.72
        height: cover.editorMode || cover.landscape ? cover.height : cover.height * 0.72

        Canvas {
            id: boardCanvas
            anchors.fill: parent

            function asset(name) {
                return "qrc:/images/" + name + ".png"
            }

            function hexPath(context, centerX, centerY, tileWidth, tileHeight) {
                context.beginPath()
                for (var corner = 0; corner < 6; ++corner) {
                    var angle = (Math.PI / 3) * corner - Math.PI / 2
                    var pointX = centerX + Math.cos(angle) * tileWidth / 2
                    var pointY = centerY + Math.sin(angle) * tileHeight / 2
                    if (corner === 0)
                        context.moveTo(pointX, pointY)
                    else
                        context.lineTo(pointX, pointY)
                }
                context.closePath()
            }

            function drawEditor(context) {
                var scale = Math.max(0.01, Math.min((width - 16) / 1758.85, (height - 16) / 1550))
                var cornerX = [86.6025403784, 0, -86.6025403784, 86.6025403784, 0, -86.6025403784]
                var cornerY = [50, 100, 50, -50, -100, -50]
                var vertexX = [1, 1, 1, -1, -1, -1]
                var vertexY = [2, 0, -2, 2, 0, -2]
                var points = ({})
                for (var i = 0; i < cover.editorTiles.length; ++i) {
                    var tile = cover.editorTiles[i]
                    var cx = width / 2 + (tile.y - 18) * 43.3012701892 * scale
                    var cy = height / 2 + (tile.x - 9) * 75 * scale
                    hexPath(context, cx, cy, 200 * scale, 200 * scale)
                    context.fillStyle = cover.editorColors[tile.resource]
                    context.fill()
                    context.strokeStyle = "#172c36"
                    context.lineWidth = Math.max(1, scale * 3)
                    context.stroke()
                    if (tile.number || tile.resource === 8) {
                        context.fillStyle = "#f3e8c8"
                        context.beginPath()
                        context.arc(cx, cy, 27 * scale, 0, Math.PI * 2)
                        context.fill()
                        context.fillStyle = tile.number === 6 || tile.number === 8 ? "#b3332a" : "#252521"
                        context.font = "bold " + Math.max(6, 32 * scale) + "px sans-serif"
                        context.textAlign = "center"
                        context.textBaseline = "middle"
                        context.fillText(tile.resource === 8 ? "?" : tile.number, cx, cy)
                    }
                    for (var v = 0; v < 6; ++v) {
                        var key = (tile.x + vertexX[v]) + ":" + (tile.y + vertexY[v])
                        points[key] = { x: cx + cornerX[v] * scale, y: cy + cornerY[v] * scale }
                    }
                }
                for (var e = 0; e < cover.editorHarbors.length; ++e) {
                    var harbor = cover.editorHarbors[e]
                    if (harbor.resource < 0) continue
                    var a = points[harbor.first.x + ":" + harbor.first.y]
                    var b = points[harbor.second.x + ":" + harbor.second.y]
                    if (!a || !b) continue
                    context.beginPath()
                    context.arc((a.x + b.x) / 2, (a.y + b.y) / 2, Math.max(2, 12 * scale), 0, Math.PI * 2)
                    context.fillStyle = harbor.resource === 0 ? "#c59b57" : cover.editorColors[harbor.resource]
                    context.fill()
                    context.strokeStyle = "#1a1a1a"
                    context.lineWidth = 1
                    context.stroke()
                }
            }

            Component.onCompleted: {
                for (var resource = 0; resource < 6; ++resource)
                    loadImage(asset("oct" + resource))
                loadImage(asset("sea"))
                loadImage(asset("tundra"))
                loadImage(asset("fog"))
                for (var number = 2; number <= 12; ++number) {
                    if (number !== 7)
                        loadImage(asset("number" + number))
                }
            }

            onImageLoaded: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            onPaint: {
                var context = getContext("2d")
                context.clearRect(0, 0, width, height)
                if (cover.editorMode) {
                    drawEditor(context)
                    return
                }
                if (!cover.hasGame)
                    return

                var boardWidth = cover.gameBridge.boardWidth
                var boardHeight = cover.gameBridge.boardHeight
                if (boardWidth < 1 || boardHeight < 1)
                    return

                var worldWidth = boardHeight === 11 ? 1100 :
                                 (boardWidth - 1) * 43.3012701892 + 200
                var worldHeight = boardHeight === 11 ? 960 : (boardHeight - 1) * 75 + 200
                var scale = Math.max(0.01, Math.min((width - 16) / worldWidth,
                                                    (height - 16) / worldHeight))
                var cells = cover.gameBridge.boardCells

                for (var index = 0; index < cells.length; ++index) {
                    var tile = cells[index]
                    if (tile.kind !== "hex")
                        continue

                    var centerX = width / 2 +
                            (tile.y - (boardWidth - 1) / 2) * 43.3012701892 * scale
                    var centerY = height / 2 +
                            (tile.x - (boardHeight - 1) / 2) * 75 * scale
                    var tileWidth = 173.2050807568 * scale
                    var tileHeight = 200 * scale
                    var isFog = tile.fog === true || tile.resource === 8
                    var texture = isFog ? asset("fog") :
                                  asset(Appearance.terrainTexture(tile.resource, cover.gameBridge.gameAppearanceMode,
                                                                  cover.gameBridge.mapLayout === 6 || cover.gameBridge.mapLayout === 10 || cover.gameBridge.mapLayout === 12))

                    if (isImageLoaded(texture)) {
                        context.save()
                        context.shadowColor = "rgba(0, 0, 0, 0.42)"
                        context.shadowBlur = 4 * scale
                        context.shadowOffsetY = 2 * scale
                        context.drawImage(texture, centerX - tileWidth / 2,
                                          centerY - tileHeight / 2, tileWidth, tileHeight)
                        context.restore()
                    } else {
                        hexPath(context, centerX, centerY, tileWidth, tileHeight)
                        context.fillStyle = isFog ? "#829c9e" :
                                            Appearance.isWater(tile.resource) ? Appearance.terrainColor(Appearance.terrainMode(tile.resource, cover.gameBridge.gameAppearanceMode, cover.gameBridge.mapLayout === 6 || cover.gameBridge.mapLayout === 10 || cover.gameBridge.mapLayout === 12)) :
                                            tile.resource === 7 ? "#c39a38" : "#c59b57"
                        context.fill()
                        context.strokeStyle = "#d9c99a"
                        context.lineWidth = Math.max(1, 1.5 * scale)
                        context.stroke()
                    }

                    if (!isFog && tile.number > 0) {
                        var numberImage = asset("number" + tile.number)
                        if (isImageLoaded(numberImage)) {
                            var tokenSize = Math.max(10, 50 * scale)
                            context.drawImage(numberImage, centerX - tokenSize / 2,
                                              centerY - tokenSize / 2, tokenSize, tokenSize)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: resourcePanel
        objectName: "coverResourcePanel"
        visible: cover.hasGame && !cover.editorMode
        x: cover.landscape ? boardArea.width : 0
        y: cover.landscape ? 0 : boardArea.height
        width: cover.landscape ? cover.width - boardArea.width : cover.width
        height: cover.landscape ? cover.height : cover.height - boardArea.height
        color: "#172932"
        opacity: 0.94
        radius: 12

        Repeater {
            model: cover.playerResources

            delegate: Item {
                width: cover.landscape ? resourcePanel.width : resourcePanel.width / 5
                height: cover.landscape ? resourcePanel.height / 5 : resourcePanel.height
                x: cover.landscape ? 0 : index * width
                y: cover.landscape ? index * height : 0

                Row {
                    visible: cover.landscape
                    anchors.centerIn: parent
                    spacing: 5

                    Image {
                        width: Math.min(30, parent.height)
                        height: width
                        anchors.verticalCenter: parent.verticalCenter
                        source: "qrc:/images/" + cover.resourceIcons[modelData.id - 1] + ".png"
                        fillMode: Image.PreserveAspectFit
                    }

                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.count
                        color: "#f4e3bf"
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }

                Column {
                    visible: !cover.landscape
                    anchors.centerIn: parent
                    spacing: 1

                    Image {
                        width: Math.min(26, parent.width)
                        height: width
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "qrc:/images/" + cover.resourceIcons[modelData.id - 1] + ".png"
                        fillMode: Image.PreserveAspectFit
                    }

                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: modelData.count
                        color: "#f4e3bf"
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }
            }
        }
    }

    Column {
        objectName: "coverMenuSummary"
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -Math.min(Theme.dp(24), cover.height * 0.1)
        width: parent.width - 2 * Theme.paddingMedium
        spacing: cover.landscape ? Theme.paddingSmall : Theme.paddingMedium
        visible: !cover.hasGame && !cover.editorMode
        Row {
            id: playerSummary
            objectName: "coverPlayerCounters"
            width: parent.width
            readonly property real iconSize: Math.min(Theme.dp(28), Math.max(Theme.dp(18), cover.height / 7),
                                                     width / 5)
            readonly property real countFontSize: Math.min(Theme.fontSizeExtraSmall,
                                                         Math.max(Theme.dp(12), cover.height / 12), width / 7)
            spacing: Math.min(Theme.paddingLarge, width / 10)
            Repeater {
                model: [
                    {type: "human", count: cover.menuPlayers - cover.menuBots, name: "Живые игроки"},
                    {type: "robot", count: cover.menuBots, name: "Боты"}
                ]
                Row {
                    spacing: Math.min(Theme.paddingSmall, playerSummary.width / 24)
                    Icon {
                        objectName: "coverPlayerIcon-" + modelData.type
                        anchors.verticalCenter: parent.verticalCenter
                        width: playerSummary.iconSize
                        height: width
                        sourceSize.width: width
                        sourceSize.height: height
                        source: "qrc:/images/player-" + modelData.type + ".svg"
                        color: Theme.primaryColor
                        Accessible.name: modelData.name
                    }
                    Label {
                        objectName: "coverPlayerCount-" + modelData.type
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.count
                        color: Theme.primaryColor
                        font.pixelSize: playerSummary.countFontSize
                    }
                }
            }
        }
        Label {
            width: parent.width
            text: cover.menuMapName
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: Theme.primaryColor
            font.pixelSize: Math.min(Theme.fontSizeSmall, Math.max(Theme.dp(14), cover.height / 10))
        }
        Label {
            width: parent.width
            text: cover.menuLayoutName
            wrapMode: Text.Wrap
            color: Theme.primaryColor
            font.pixelSize: Math.min(Theme.fontSizeExtraSmall, Math.max(Theme.dp(12), cover.height / 12))
        }
    }

    CoverActionList {
        enabled: !cover.hasGame && !cover.editorMode && cover.menuCanStart &&
                 cover.gameBridge && !cover.gameBridge.hasSavedGame
        CoverAction {
            iconSource: "image://theme/icon-cover-new"
            onTriggered: cover.startRequested()
        }
    }
    CoverActionList {
        enabled: !cover.hasGame && !cover.editorMode && cover.menuCanStart &&
                 cover.gameBridge && cover.gameBridge.hasSavedGame
        CoverAction {
            iconSource: "image://theme/icon-cover-new"
            onTriggered: cover.startRequested()
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-play"
            onTriggered: cover.resumeRequested()
        }
    }
    CoverActionList {
        enabled: !cover.hasGame && !cover.editorMode && !cover.menuCanStart &&
                 cover.gameBridge && cover.gameBridge.hasSavedGame
        CoverAction {
            iconSource: "image://theme/icon-cover-play"
            onTriggered: cover.resumeRequested()
        }
    }

    Connections {
        target: cover.gameBridge

        onStateChanged: {
            boardCanvas.requestPaint()
            seaCanvas.requestPaint()
        }
        onAppearanceChanged: {
            boardCanvas.requestPaint()
            seaCanvas.requestPaint()
        }
        onGameAppearanceChanged: {
            boardCanvas.requestPaint()
            seaCanvas.requestPaint()
        }
    }
}
