import QtQuick 2.0
import Sailfish.Silica 1.0

SilicaItem {
    id: menu
    default property alias menuData: content.data
    property bool opened: false
    property Item anchorItem
    property Item parentMenu
    property bool dismissOnOutsidePress: true
    property string title
    property real preferredWidth: Theme.dp(360)
    readonly property real margin: Theme.paddingSmall
    readonly property real panelX: panel.x
    readonly property real panelWidth: panel.width
    property alias panelItem: panel
    readonly property real minimumX: Math.max(margin, Math.min(
        parentMenu ? parentMenu.panelX + Theme.dp(32) : Theme.dp(32), width - Theme.dp(160) - margin))
    signal closed()
    anchors.fill: parent
    visible: opened
    enabled: opened
    z: parentMenu ? parentMenu.z + 1 : 20
    function open(anchor) {
        anchorItem = anchor
        opened = true
    }
    function close() { opened = false }
    onOpenedChanged: if (!opened) closed()
    data: [
        InverseMouseArea {
            anchors.fill: panel
            stealPress: true
            onPressedOutside: if (menu.dismissOnOutsidePress) menu.close()
        },
        Rectangle {
            id: panel
            objectName: "rightMenuPanel"
            width: Math.max(0, Math.min(menu.preferredWidth, menu.width - menu.minimumX - menu.margin))
            height: Math.min(layout.height + 2 * Theme.paddingMedium, menu.height - 2 * menu.margin)
            x: Math.max(menu.minimumX, Math.min(menu.width - width - menu.margin,
                menu.anchorItem ? menu.anchorItem.mapToItem(menu, menu.anchorItem.width, 0).x + menu.margin :
                                  menu.minimumX))
            y: Math.max(menu.margin, Math.min(menu.height - height - menu.margin,
                menu.anchorItem ? menu.anchorItem.mapToItem(menu, 0, 0).y : menu.margin))
            radius: Theme.paddingMedium
            color: Qt.tint(Theme.rgba(palette.highlightColor, 1),
                           palette.colorScheme === Theme.DarkOnLight ? "#f2ffffff" : "#f2000000")
            border.width: Theme.dp(1)
            border.color: Theme.rgba(palette.primaryColor, 0.15)
            SilicaFlickable {
                anchors.fill: parent
                anchors.margins: Theme.paddingMedium
                contentHeight: layout.height
                clip: true
                Column {
                    id: layout
                    width: parent.width
                    spacing: Theme.paddingMedium
                    Label {
                        width: parent.width
                        text: menu.title
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeMedium
                        color: palette.highlightColor
                    }
                    Column {
                        id: content
                        width: parent.width
                        spacing: Theme.paddingSmall
                    }
                }
                VerticalScrollDecorator {}
            }
        },
        Connections {
            target: menu.parentMenu
            onOpenedChanged: if (!menu.parentMenu.opened) menu.close()
        }
    ]
}
