import QtQuick 2.0
import Sailfish.Silica 1.0
import Aurora.Controls 1.0 as Aurora
import "Appearance.js" as Appearance

Page {
    id: editorPage
    objectName: "mapEditorPage"
    property var editor
    allowedOrientations: Orientation.All
    property bool harborMode: false
    property int terrainIndex: 6
    property int numberIndex: 4
    property int harborIndex: 0
    property string pendingName: ""
    readonly property var standardMapIds: Appearance.mapIds(game.appearanceMode)
    readonly property var standardMapNames: Appearance.mapNames(game.appearanceMode)
    property real zoom: 1
    property Item activeSaveStack
    property var terrainNames: ["", "Пастбище", "Горы", "Холмы", "Лес", "Поля", "Море", "Золото", "Туман", "Пустыня", "Тундра", "Пустыня"]
    readonly property var terrainTypes: [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]
    property var colors: ["#c59b57", "#7dba65", "#7c8790", "#b76c45", "#39714d", "#d9b84e", "#326779", "#e4bd42", "#8095a1", "#d9b876", "#a8bab3", "#d9b876"]
    property var numbers: [2, 3, 4, 5, 6, 8, 9, 10, 11, 12]
    function resetViewport() {
        zoom = 1
        if (editorSplit.firstItem) editorSplit.firstItem.resetViewport()
    }
    function navigateWithMouse(forward) {
        if (editorSplit.count < 2)
            return false
        if (activeSaveStack) {
            var current = activeSaveStack.currentPage
            if (current && current.objectName === "saveMapDialog") {
                if (forward) current.accept()
                else current.reject()
                return true
            }
            if (!activeSaveStack.busy) {
                if (forward && activeSaveStack.forwardNavigation)
                    activeSaveStack.navigateForward(PageStackAction.Animated)
                else if (!forward && activeSaveStack.backNavigation)
                    activeSaveStack.navigateBack(PageStackAction.Animated)
            }
        }
        return true
    }

    Aurora.SplitView {
        id: editorSplit
        objectName: "editorSplitView"
        anchors.fill: parent
        readonly property bool wide: width > height && width >= Theme.dp(720)
        function layoutPanels() {
            setMinActiveItems(1, Aurora.SplitView.Immediate)
            setMaxActiveItems(count > 1 && wide ? 2 : 1, Aurora.SplitView.Immediate)
            if (count > 1) {
                if (wide) setMinActiveItems(2, Aurora.SplitView.Immediate)
                scrollFirstActiveItemForward(1, Aurora.SplitView.Immediate)
            }
        }
        function openSave() {
            if (count > 1) return
            if (!saveCloseTimer.retry) editorPage.pendingName = editorPage.editor.draftName
            saveCloseTimer.retry = false
            push(savePane, {}, 4, Aurora.SplitView.Immediate)
            layoutPanels()
        }
        function closeSave() {
            if (count < 2) return
            setMinActiveItems(1, Aurora.SplitView.Immediate)
            pop(null, Aurora.SplitView.Immediate)
            layoutPanels()
        }
        Component.onCompleted: {
            push(editorPane, {}, 8, Aurora.SplitView.Immediate)
            layoutPanels()
        }
        onWideChanged: layoutPanels()
    }

    Timer {
        id: saveCloseTimer
        interval: 500
        property bool saved: false
        property bool retry: false
        onTriggered: {
            editorSplit.closeSave()
            if (saved) pageStack.pop()
            else if (retry) editorSplit.openSave()
        }
    }

    Component {
        id: savePane
        PageStack {
            id: saveStack
            Component.onCompleted: {
                push(saveBase, {}, PageStackAction.Immediate)
                push(saveDialog, {}, PageStackAction.Immediate)
                editorPage.activeSaveStack = saveStack
            }
            Component { id: saveBase; Page { allowedOrientations: Orientation.All } }
            Component {
                id: saveDialog
                Dialog {
                    id: saveDialogItem
                    objectName: "saveMapDialog"
                    allowedOrientations: Orientation.All
                    canAccept: mapName.text.trim().length > 0
                    SilicaFlickable {
                        anchors.fill: parent
                        contentHeight: saveContent.height
                        Column {
                            id: saveContent
                            width: parent.width
                            DialogHeader { title: "Сохранить карту"; acceptText: "Сохранить"; cancelText: "Отмена" }
                            TextField {
                                id: mapName
                                objectName: "mapName"
                                width: parent.width
                                label: "Название карты"
                                placeholderText: "Название карты"
                                maximumLength: 80
                                text: editorPage.pendingName
                            }
                            Label {
                                x: Theme.horizontalPageMargin
                                width: parent.width - 2 * x
                                visible: editorPage.editor.savedNames.length > 0
                                text: "Сохранённые карты будут заменены этой картой."
                                color: palette.secondaryColor
                                wrapMode: Text.Wrap
                            }
                            Label {
                                x: Theme.horizontalPageMargin
                                width: parent.width - 2 * x
                                wrapMode: Text.Wrap
                                text: Appearance.status(editorPage.editor.status, game.appearanceMode)
                                color: palette.secondaryColor
                            }
                        }
                    }
                    onAccepted: {
                        editorPage.pendingName = mapName.text
                        saveCloseTimer.saved = editorPage.editor.saveDraft(mapName.text)
                        saveCloseTimer.retry = !saveCloseTimer.saved
                        saveCloseTimer.restart()
                    }
                    onRejected: {
                        saveCloseTimer.saved = false
                        saveCloseTimer.retry = false
                        saveCloseTimer.restart()
                    }
                }
            }
        }
    }

    Component {
        id: editorPane
        Item {
            objectName: "editorPane"
            function resetViewport() { mapPinch.clampViewport(); mapCanvas.requestPaint() }
            Connections { target: editorPage; onHarborModeChanged: mapCanvas.requestPaint() }
            Connections { target: editorPage.editor; onChanged: mapCanvas.requestPaint() }
            Connections { target: game; onAppearanceChanged: mapCanvas.requestPaint() }
            Label {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Theme.paddingMedium
                z: 2
                text: Appearance.status(editorPage.editor.status, game.appearanceMode)
                color: "white"
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.Wrap
                style: Text.Outline
                styleColor: "black"
            }
            Aurora.AppBar {
                id: editorBar
                objectName: "editorAppBar"
                width: parent.width
                background: true
                readonly property real buttonWidth: Math.min(Theme.dp(70), width / 5)
                Aurora.AppBarSpacer {}
                Aurora.AppBarButton {
                    id: terrainButton
                    objectName: "editorTerrainButton"
                    preferredWidth: editorBar.buttonWidth
                    context: "Местность: " + editorPage.terrainNames[editorPage.terrainIndex]
                    Accessible.name: context
                    onClicked: terrainMenu.open(terrainButton)
                    Icon { anchors.centerIn: parent; width: Theme.dp(32); height: width; source: "qrc:/images/editor-terrain.svg"; color: terrainButton.color }
                }
                Aurora.AppBarButton {
                    id: numberButton
                    objectName: "editorNumberButton"
                    preferredWidth: editorBar.buttonWidth
                    context: "Число: " + editorPage.numbers[editorPage.numberIndex]
                    Accessible.name: context
                    onClicked: numberMenu.open(numberButton)
                    Label { anchors.centerIn: parent; text: editorPage.numbers[editorPage.numberIndex]; font.pixelSize: Theme.fontSizeMedium; color: numberButton.color }
                }
                Aurora.AppBarButton {
                    id: harborButton
                    objectName: "editorHarborButton"
                    preferredWidth: editorBar.buttonWidth
                    context: "Гавани"
                    Accessible.name: context
                    onClicked: harborMenu.open(harborButton)
                    Icon { anchors.centerIn: parent; width: Theme.dp(32); height: width; source: "qrc:/images/editor-harbor.svg"; color: harborButton.color }
                }
                Aurora.AppBarButton {
                    id: templateButton
                    objectName: "editorTemplateButton"
                    preferredWidth: editorBar.buttonWidth
                    context: "Шаблон карты"
                    Accessible.name: context
                    onClicked: templateMenu.open(templateButton)
                    Icon { anchors.centerIn: parent; width: Theme.dp(32); height: width; source: "qrc:/images/editor-template.svg"; color: templateButton.color }
                }
                Aurora.AppBarButton {
                    id: saveButton
                    objectName: "saveCustomMapButton"
                    preferredWidth: editorBar.buttonWidth
                    context: "Сохранить карту"
                    Accessible.name: context
                    onClicked: editorSplit.openSave()
                    Icon { anchors.centerIn: parent; width: Theme.dp(32); height: width; source: "qrc:/images/editor-save.svg"; color: saveButton.color }
                }
            }

            PinchArea {
                id: mapPinch
                objectName: "editorMapPinch"
                anchors.top: editorBar.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                property real startingZoom: 1
                property real focusX: 0
                property real focusY: 0

                function clampViewport() {
                    if (!mapViewport || !mapCanvas) return
                    mapViewport.contentX = Math.max(0, Math.min(mapCanvas.width - mapViewport.width,
                                                               mapViewport.contentX))
                    mapViewport.contentY = Math.max(0, Math.min(mapCanvas.height - mapViewport.height,
                                                               mapViewport.contentY))
                }
                function zoomAt(value, x, y, anchorX, anchorY) {
                    editorPage.zoom = Math.max(1, Math.min(3, value))
                    mapViewport.contentX = anchorX * editorPage.zoom - x
                    mapViewport.contentY = anchorY * editorPage.zoom - y
                    clampViewport()
                }
                onWidthChanged: clampViewport()
                onHeightChanged: clampViewport()
                onPinchStarted: {
                    mapViewport.cancelFlick()
                    startingZoom = editorPage.zoom
                    focusX = (mapViewport.contentX + pinch.center.x) / startingZoom
                    focusY = (mapViewport.contentY + pinch.center.y) / startingZoom
                }
                onPinchUpdated: {
                    zoomAt(startingZoom * pinch.scale, pinch.center.x, pinch.center.y, focusX, focusY)
                }
                onPinchFinished: clampViewport()

                Item {
                    id: terrainCursorAnchor
                    width: 1
                    height: 1
                }

            SilicaFlickable {
                id: mapViewport
                objectName: "editorMapViewport"
                anchors.fill: parent
                contentWidth: mapCanvas.width
                contentHeight: mapCanvas.height
                clip: true
                interactive: editorPage.zoom > 1 && !mapPinch.pinch.active

                Canvas {
                    id: mapCanvas
                    width: mapViewport.width * editorPage.zoom
                    height: mapViewport.height * editorPage.zoom
                    property var centers: []
                    property var edgePoints: []
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()

                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        ctx.fillStyle = game.appearanceMode === 0 ? "#172c36" : Appearance.background(game.appearanceMode)[2]
                        ctx.fillRect(0, 0, width, height)
                        var scale = Math.min((width - 20) / 1758.85, (height - 20) / 1550)
                        var cornerX = [86.6025403784, 0, -86.6025403784, 86.6025403784, 0, -86.6025403784]
                        var cornerY = [50, 100, 50, -50, -100, -50]
                        var vertexX = [1, 1, 1, -1, -1, -1]
                        var vertexY = [2, 0, -2, 2, 0, -2]
                        var order = [4, 3, 0, 1, 2, 5]
                        var points = ({})
                        var counts = ({})
                        var tileCenters = []
                        var tiles = editorPage.editor ? editorPage.editor.tiles : []
                        for (var i = 0; i < tiles.length; ++i) {
                            var tile = tiles[i]
                            var cx = width / 2 + (tile.y - 18) * 43.3012701892 * scale
                            var cy = height / 2 + (tile.x - 9) * 75 * scale
                            tileCenters.push({x: cx, y: cy, index: tile.index})
                            ctx.beginPath()
                            for (var j = 0; j < order.length; ++j) {
                                var n = order[j]
                                var px = cx + cornerX[n] * scale
                                var py = cy + cornerY[n] * scale
                                if (j === 0) ctx.moveTo(px, py)
                                else ctx.lineTo(px, py)
                            }
                            ctx.closePath()
                            ctx.fillStyle = editorPage.colors[tile.resource]
                            ctx.fill()
                            ctx.strokeStyle = "#172c36"
                            ctx.lineWidth = Math.max(1, scale * 3)
                            ctx.stroke()
                            if (tile.number || tile.resource === 8) {
                                ctx.fillStyle = "#f3e8c8"
                                ctx.beginPath()
                                ctx.arc(cx, cy, 27 * scale, 0, Math.PI * 2)
                                ctx.fill()
                                ctx.fillStyle = tile.number === 6 || tile.number === 8 ? "#b3332a" : "#252521"
                                ctx.font = "bold " + Math.max(8, 32 * scale) + "px sans-serif"
                                ctx.textAlign = "center"
                                ctx.textBaseline = "middle"
                                ctx.fillText(tile.resource === 8 ? "?" : tile.number, cx, cy)
                            }
                            for (var v = 0; v < 6; ++v) {
                                var key = (tile.x + vertexX[v]) + ":" + (tile.y + vertexY[v])
                                if (!points[key]) { points[key] = {x: 0, y: 0}; counts[key] = 0 }
                                points[key].x += cx + cornerX[v] * scale
                                points[key].y += cy + cornerY[v] * scale
                                counts[key]++
                            }
                        }
                        for (var key in points) {
                            points[key].x /= counts[key]
                            points[key].y /= counts[key]
                        }
                        var edgePoints = []
                        var edges = editorPage.editor ? editorPage.editor.coastalEdges : []
                        for (var e = 0; e < edges.length; ++e) {
                            var edge = edges[e]
                            var a = points[edge.first.x + ":" + edge.first.y]
                            var b = points[edge.second.x + ":" + edge.second.y]
                            if (!a || !b) continue
                            var x = (a.x + b.x) / 2
                            var y = (a.y + b.y) / 2
                            edgePoints.push({x: x, y: y, edgeX: edge.x, edgeY: edge.y})
                            if (editorPage.harborMode || edge.resource >= 0) {
                                ctx.beginPath()
                                ctx.arc(x, y, Math.max(3, 12 * scale), 0, Math.PI * 2)
                                ctx.fillStyle = edge.resource < 0 ? "#ffffff" :
                                                edge.resource === 0 ? "#c59b57" : editorPage.colors[edge.resource]
                                ctx.fill()
                                ctx.strokeStyle = "#1a1a1a"
                                ctx.lineWidth = 1
                                ctx.stroke()
                            }
                        }
                        centers = tileCenters
                        mapCanvas.edgePoints = edgePoints
                    }

                    MouseArea {
                        objectName: "editorMapTouch"
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onPressed: {
                            if (mapToItem(editorPage, mouse.x, mouse.y).x <= Theme.dp(24))
                                mouse.accepted = false
                        }
                        onClicked: {
                            if (mouse.button === Qt.RightButton) {
                                var cursor = mapCanvas.mapToItem(mapPinch, mouse.x, mouse.y)
                                terrainCursorAnchor.x = cursor.x
                                terrainCursorAnchor.y = cursor.y
                                terrainMenu.open(terrainCursorAnchor)
                                return
                            }
                            var candidates = editorPage.harborMode ? mapCanvas.edgePoints : mapCanvas.centers
                            var best = null
                            var distance = Infinity
                            for (var i = 0; i < candidates.length; ++i) {
                                var dx = mouse.x - candidates[i].x
                                var dy = mouse.y - candidates[i].y
                                var d = Math.sqrt(dx * dx + dy * dy)
                                if (d < distance) { distance = d; best = candidates[i] }
                            }
                            var scale = Math.min((mapCanvas.width - 20) / 1758.85,
                                                 (mapCanvas.height - 20) / 1550)
                            if (!best || distance > (editorPage.harborMode ? Math.max(10, 30 * scale) : 100 * scale))
                                return
                            if (editorPage.harborMode)
                                editorPage.editor.setHarbor(best.edgeX, best.edgeY, editorPage.harborIndex - 1)
                            else
                                editorPage.editor.setTile(best.index, editorPage.terrainIndex,
                                               editorPage.numbers[editorPage.numberIndex])
                        }
                        onWheel: {
                            if (wheel.angleDelta.y === 0 || terrainMenu.opened || numberMenu.opened ||
                                    harborMenu.opened || templateMenu.opened) {
                                wheel.accepted = false
                                return
                            }
                            var cursor = mapCanvas.mapToItem(mapPinch, wheel.x, wheel.y)
                            mapViewport.cancelFlick()
                            var zoom = editorPage.zoom
                            mapPinch.zoomAt(zoom * Math.pow(1.2, wheel.angleDelta.y / 120),
                                cursor.x, cursor.y, (mapViewport.contentX + cursor.x) / zoom,
                                (mapViewport.contentY + cursor.y) / zoom)
                        }
                    }
                }
            }

            }

            FitPopupMenu {
                id: terrainMenu
                objectName: "editorTerrainMenu"
                viewportItem: editorPage
                targetMenuHeight: Theme.dp(360)
                menuHeaderText: "Местность"
                Repeater {
                    model: editorPage.terrainTypes
                    delegate: Aurora.PopupMenuItem {
                        objectName: "editorTerrain" + modelData
                        text: editorPage.terrainNames[modelData]
                        onClicked: { editorPage.terrainIndex = modelData; editorPage.harborMode = false }
                    }
                }
            }
            FitPopupMenu {
                id: numberMenu
                viewportItem: editorPage
                targetMenuHeight: Theme.dp(360)
                menuHeaderText: "Число клетки"
                Repeater {
                    model: editorPage.numbers
                    delegate: Aurora.PopupMenuItem {
                        objectName: "editorNumber" + index
                        text: modelData
                        onClicked: { editorPage.numberIndex = index; editorPage.harborMode = false }
                    }
                }
            }
            FitPopupMenu {
                id: harborMenu
                viewportItem: editorPage
                targetMenuHeight: Theme.dp(360)
                menuHeaderText: "Гавани"
                Repeater {
                    model: ["Удалить гавань", "Любой ресурс 3:1", "Овца 2:1", "Руда 2:1",
                            "Глина 2:1", "Дерево 2:1", "Пшеница 2:1"]
                    delegate: Aurora.PopupMenuItem {
                        objectName: "editorHarbor" + index
                        text: modelData
                        onClicked: { editorPage.harborIndex = index; editorPage.harborMode = true }
                    }
                }
            }
            FitPopupMenu {
                id: templateMenu
                objectName: "editorTemplateMenu"
                viewportItem: editorPage
                targetMenuHeight: Theme.dp(400)
                property int deleteIndex: -1
                menuHeaderText: "Шаблон карты"
                onAboutToShow: deleteIndex = -1
                Repeater {
                    model: editorPage.standardMapNames
                    delegate: Aurora.PopupMenuItem {
                        objectName: "standardTemplate" + index
                        text: modelData
                        onClicked: if (editorPage.editor.useStandardTemplate(editorPage.standardMapIds[index], game.appearanceMode))
                                       editorPage.resetViewport()
                    }
                }
                Repeater {
                    model: editorPage.editor.savedNames
                    delegate: Aurora.PopupMenuItem {
                        objectName: "savedTemplate" + index
                        text: modelData
                        hint: "Создать копию"
                        onClicked: if (editorPage.editor.useSavedTemplate(index)) editorPage.resetViewport()
                    }
                }
                Repeater {
                    model: editorPage.editor.savedNames
                    delegate: Aurora.PopupMenuItem {
                        objectName: "editSavedMap" + index
                        text: "Редактировать: " + modelData
                        onClicked: {
                            editorPage.editor.beginEdit(index)
                            editorPage.resetViewport()
                        }
                    }
                }
                Repeater {
                    model: editorPage.editor.savedNames
                    delegate: Aurora.PopupMenuItem {
                        objectName: "deleteSavedMap" + index
                        text: templateMenu.deleteIndex === index ? "Подтвердить удаление: " + modelData :
                                                                  "Удалить: " + modelData
                        closeOnClick: false
                        onClicked: {
                            if (templateMenu.deleteIndex !== index) {
                                templateMenu.deleteIndex = index
                            } else {
                                var target = index
                                templateMenu.deleteIndex = -1
                                templateMenu.close()
                                if (editorPage.editor.removeMap(target)) {
                                    editorPage.editor.beginNew()
                                    editorPage.resetViewport()
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
