import QtQuick 2.0
import Sailfish.Silica 1.0
import "Appearance.js" as Appearance

Item {
    id: promo
    objectName: "promoBoard"
    property bool animating: true
    readonly property bool running: animating && Qt.application.active
    property int captionIndex: 0
    property int mapIndex: 0
    property int buildStep: 0
    readonly property var corners: [
        { x: 0, y: -0.5 }, { x: 0.5, y: -0.25 }, { x: 0.5, y: 0.25 },
        { x: 0, y: 0.5 }, { x: -0.5, y: 0.25 }, { x: -0.5, y: -0.25 }
    ]
    readonly property var captions: ["Исследуйте новые карты",
                                     "Стройте города и морские пути",
                                     "Торгуйте, исследуйте, побеждайте"]
    readonly property var tiles: {
        var result = []
        var maps = [
            [4, 1, 5, 2, 3, 1, 4, 5, 2, 6, 3, 4, 1, 5, 2, 3, 4, 1, 5],
            [6, 1, 6, 4, 5, 2, 6, 6, 1, 6, 3, 6, 2, 4, 5, 6, 6, 1, 6],
            [4, 6, 5, 2, 3, 1, 6, 6, 5, 6, 2, 4, 6, 3, 1, 6, 4, 6, 5]
        ]
        var resources = maps[mapIndex]
        for (var r = -2; r <= 2; ++r)
            for (var q = -2; q <= 2; ++q)
                if (Math.abs(q + r) <= 2)
                    result.push({ q: q, r: r, resource: resources[result.length] })
        return result
    }

    clip: true
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: game.appearanceMode === 0 ? "#123d54" : Appearance.background(game.appearanceMode)[0] }
            GradientStop { position: 0.6; color: game.appearanceMode === 0 ? "#1d5469" : Appearance.background(game.appearanceMode)[1] }
            GradientStop { position: 1; color: game.appearanceMode === 0 ? "#102c40" : Appearance.background(game.appearanceMode)[2] }
        }
    }
    Image {
        width: Math.max(parent.width, parent.height) * 1.8
        height: width
        anchors.centerIn: parent
        source: "qrc:/images/" + Appearance.texture(game.appearanceMode) + ".png"
        fillMode: Image.PreserveAspectCrop
        opacity: 0.18
        SequentialAnimation on rotation {
            running: promo.running
            loops: Animation.Infinite
            NumberAnimation { from: -8; to: 8; duration: 18000; easing.type: Easing.InOutSine }
            NumberAnimation { to: -8; duration: 18000; easing.type: Easing.InOutSine }
        }
    }
    Item {
        id: island
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -parent.height * 0.05
        width: parent.width * 0.88
        height: parent.height * 0.68
        readonly property real tileHeight: Math.min(width / 4.330127019, height / 4)
        readonly property real tileWidth: tileHeight * 0.8660254038
        SequentialAnimation on opacity {
            running: promo.running
            loops: Animation.Infinite
            PauseAnimation { duration: 18000 }
            NumberAnimation { from: 1; to: 0; duration: 500 }
            ScriptAction {
                script: {
                    promo.mapIndex = (promo.mapIndex + 1) % 3
                    promo.buildStep = 0
                }
            }
            NumberAnimation { from: 0; to: 1; duration: 500 }
        }
        SequentialAnimation on scale {
            running: promo.running
            loops: Animation.Infinite
            NumberAnimation { from: 0.96; to: 1.02; duration: 7000; easing.type: Easing.InOutSine }
            NumberAnimation { to: 0.96; duration: 7000; easing.type: Easing.InOutSine }
        }
        Repeater {
            model: promo.tiles
            delegate: Image {
                objectName: "promoTile" + index
                x: island.width / 2 + (modelData.q + modelData.r / 2) * island.tileWidth - width / 2
                y: island.height / 2 + modelData.r * island.tileHeight * 0.75 - height / 2
                width: island.tileWidth
                height: island.tileHeight
                source: "qrc:/images/" + (modelData.resource === 6
                        ? Appearance.texture(game.appearanceMode) : "oct" + modelData.resource) + ".png"
                fillMode: Image.PreserveAspectFit
            }
        }
        Repeater {
            model: [
                { from: 0, to: 1, color: "yellow", step: 2 },
                { from: 2, to: 3, color: "red", step: 4 },
                { from: 4, to: 5, color: "green", step: 6 },
                { from: 5, to: 0, color: "yellow", step: 7 },
                { from: 1, to: 2, color: "red", step: 8 },
                { from: 3, to: 4, color: "green", step: 10 }
            ]
            delegate: Image {
                objectName: "promoRoad" + index
                readonly property var a: promo.corners[modelData.from]
                readonly property var b: promo.corners[modelData.to]
                readonly property real dx: (b.x - a.x) * island.tileWidth
                readonly property real dy: (b.y - a.y) * island.tileHeight
                height: Math.sqrt(dx * dx + dy * dy)
                width: height * 0.42
                x: island.width / 2 + (a.x + b.x) * island.tileWidth / 2 - width / 2
                y: island.height / 2 + (a.y + b.y) * island.tileHeight / 2 - height / 2
                rotation: Math.atan2(dy, dx) * 180 / Math.PI - 90
                source: "qrc:/images/road_" + modelData.color + ".png"
                opacity: promo.buildStep >= modelData.step ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 300 } }
            }
        }
        Repeater {
            model: [
                { corner: 0, color: "yellow", tint: "#e7c44c", step: 1, cityStep: 9 },
                { corner: 2, color: "red", tint: "#e4544f", step: 3, cityStep: 11 },
                { corner: 4, color: "green", tint: "#66b96d", step: 5, cityStep: 13 }
            ]
            delegate: Item {
                objectName: "promoBuilding" + index
                readonly property var corner: promo.corners[modelData.corner]
                width: island.tileWidth * 0.28
                height: island.tileHeight * 0.22
                x: island.width / 2 + corner.x * island.tileWidth - width / 2
                y: island.height / 2 + corner.y * island.tileHeight - height / 2
                opacity: promo.buildStep >= modelData.step ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 300 } }
                Canvas {
                    objectName: "promoSettlement" + index
                    anchors.fill: parent
                    visible: promo.buildStep < modelData.cityStep
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        function tent(x, y, w, h) {
                            ctx.save()
                            ctx.translate(x, y)
                            ctx.beginPath()
                            ctx.moveTo(0, -h * 0.5)
                            ctx.quadraticCurveTo(-w * 0.5, -h * 0.3, -w * 0.5, h * 0.2)
                            ctx.quadraticCurveTo(-w * 0.4, 0, -w * 0.24, -h * 0.08)
                            ctx.quadraticCurveTo(-w * 0.04, h * 0.12, -w * 0.025, h * 0.5)
                            ctx.lineTo(w * 0.025, h * 0.5)
                            ctx.quadraticCurveTo(w * 0.04, h * 0.12, w * 0.24, -h * 0.08)
                            ctx.quadraticCurveTo(w * 0.4, 0, w * 0.5, h * 0.2)
                            ctx.quadraticCurveTo(w * 0.5, -h * 0.3, 0, -h * 0.5)
                            ctx.closePath()
                            ctx.fillStyle = modelData.tint
                            ctx.fill()
                            ctx.save()
                            ctx.clip()
                            ctx.fillStyle = "rgba(0, 0, 0, 0.14)"
                            ctx.fillRect(0, -h / 2, w / 2, h)
                            ctx.restore()
                            ctx.strokeStyle = "#33291e"
                            ctx.lineWidth = Math.max(0.7, width * 0.02)
                            ctx.stroke()
                            ctx.restore()
                        }
                        tent(width * 0.3, height * 0.34, width * 0.45, height * 0.55)
                        tent(width * 0.7, height * 0.34, width * 0.45, height * 0.55)
                        tent(width * 0.5, height * 0.66, width * 0.55, height * 0.7)
                    }
                }
                Image {
                    objectName: "promoCity" + index
                    anchors.fill: parent
                    visible: promo.buildStep >= modelData.cityStep
                    source: "qrc:/images/house1_" + modelData.color + ".png"
                    fillMode: Image.PreserveAspectFit
                }
            }
        }
    }
    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.paddingLarge
        spacing: Theme.paddingSmall
        Label {
            width: parent.width
            text: "Постройте свой остров"
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Math.min(Theme.fontSizeLarge, promo.width / 12)
            font.bold: true
            color: "#f4e3bf"
            wrapMode: Text.Wrap
        }
        Label {
            width: parent.width
            text: promo.captions[promo.captionIndex]
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Math.min(Theme.fontSizeSmall, promo.width / 18)
            color: "#b9d1ce"
            wrapMode: Text.Wrap
        }
    }
    Timer {
        interval: 6000
        repeat: true
        running: promo.running
        onTriggered: promo.captionIndex = (promo.captionIndex + 1) % promo.captions.length
    }
    Timer {
        interval: 1300
        repeat: true
        running: promo.running
        onTriggered: if (promo.buildStep < 13) ++promo.buildStep
    }
}
