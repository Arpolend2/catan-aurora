import QtQuick 2.0
import Sailfish.Silica 1.0
import Aurora.Controls 1.0 as Aurora

RightMenu {
    id: dialog
    objectName: "newGameMenu"
    property var settings
    property var gameBridge
    property string mapDeleteError: ""
    property var mapDeleteMenu: FitPopupMenu {
        id: mapDeleteMenu
        objectName: "mapDeleteMenu"
        viewportItem: dialog
        targetMenuHeight: Theme.dp(180)
        parent: dialog
        property string mapName: ""
        menuHeaderText: mapName
        Aurora.PopupMenuItem {
            objectName: "deleteSelectedMap"
            text: "Удалить карту"
            onClicked: deleteMapTimer.restart()
        }
    }
    property var deleteMapTimer: Timer {
        id: deleteMapTimer
        interval: 0
        onTriggered: {
            var saved = dialog.gameBridge.mapEditor.savedNames
            var index = saved.indexOf(mapDeleteMenu.mapName)
            if (index < 0) {
                dialog.mapDeleteError = "Карта не найдена."
                return
            }
            var mapIndex = dialog.settings.standardMapNames.length + index
            var selected = dialog.settings.menuMapIndex
            dialog.settings.menuMapIndex = 0
            if (!dialog.gameBridge.mapEditor.removeMap(index)) {
                dialog.settings.menuMapIndex = selected
                dialog.mapDeleteError = dialog.gameBridge.mapEditor.status
                return
            }
            dialog.mapDeleteError = ""
            dialog.settings.menuMapIndex = selected === mapIndex ? 0 :
                                           selected > mapIndex ? selected - 1 : selected
        }
    }
    onClosed: {
        mapChoices.close()
        mapDeleteMenu.close()
        deleteMapTimer.stop()
        mapDeleteError = ""
    }
    signal startRequested()
    title: "Новая игра"
    ComboBox {
        objectName: "playerCountSelector"
        width: parent.width
        label: "Всего игроков"
        currentIndex: dialog.settings.menuPlayers - 2
        onCurrentIndexChanged: {
            dialog.settings.menuPlayers = currentIndex + 2
            if (dialog.settings.menuBots >= dialog.settings.menuPlayers)
                dialog.settings.menuBots = dialog.settings.menuPlayers - 1
        }
        menu: ContextMenu {
            MenuItem { text: "2 игрока" }
            MenuItem { text: "3 игрока" }
            MenuItem { text: "4 игрока" }
        }
    }
    ComboBox {
        id: botSelector
        objectName: "botSelector"
        width: parent.width
        label: "Соперники-боты"
        currentIndex: dialog.settings.menuBots
        onCurrentIndexChanged: dialog.settings.menuBots = currentIndex
        menu: ContextMenu {
            MenuItem { text: "Без ботов" }
            MenuItem { text: "1 бот" }
            MenuItem { text: "2 бота"; enabled: dialog.settings.menuPlayers > 2 }
            MenuItem { text: "3 бота"; enabled: dialog.settings.menuPlayers > 3 }
        }
    }
    ComboBox {
        objectName: "botDifficultySelector"
        width: parent.width
        label: "Сложность ботов"
        visible: dialog.settings.menuBots > 0
        currentIndex: dialog.settings.menuBotDifficulty
        onCurrentIndexChanged: if (currentIndex >= 0) dialog.settings.menuBotDifficulty = currentIndex
        menu: ContextMenu {
            MenuItem { text: "Лёгкая" }
            MenuItem { text: "Средняя" }
            MenuItem { text: "Сложная" }
        }
    }
    ComboBox {
        id: mapSelector
        objectName: "mapSelector"
        width: parent.width
        label: "Карта"
        _forceInplaceOpen: true
        currentIndex: dialog.settings.menuMapIndex
        onCurrentIndexChanged: if (currentIndex >= 0) dialog.settings.menuMapIndex = currentIndex
        menu: ContextMenu {
            id: mapChoices
            objectName: "mapChoices"
            onPressAndHold: {
                var item = _highlightedItem
                if (!item || item.savedMapName === undefined || _flickableMoved)
                    return
                dialog.mapDeleteError = ""
                mapDeleteMenu.mapName = item.savedMapName
                _setHighlightedItem(null)
                _flickableMoved = true
                close()
                mapDeleteMenu.open(mapSelector)
            }
            Repeater {
                model: dialog.settings.standardMapNames
                delegate: MenuItem {
                    objectName: "selectMap" + index
                    text: modelData
                }
            }
            Repeater {
                model: dialog.gameBridge.mapEditor.savedNames
                delegate: MenuItem {
                    objectName: "selectMap" + (dialog.settings.standardMapNames.length + index)
                    text: modelData
                    property string savedMapName: modelData
                }
            }
        }
    }
    Label {
        width: parent.width
        visible: dialog.mapDeleteError.length > 0
        text: dialog.mapDeleteError
        color: palette.highlightColor
        wrapMode: Text.Wrap
    }
    ComboBox {
        width: parent.width
        label: "Раскладка"
        enabled: dialog.settings.menuMapIndex < dialog.settings.standardMapIds.length
        currentIndex: dialog.settings.menuBalanced ? 1 : 0
        onCurrentIndexChanged: dialog.settings.menuBalanced = currentIndex === 1
        menu: ContextMenu {
            MenuItem { text: "Случайная" }
            MenuItem { text: "Сбалансированная" }
        }
    }
    Label {
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * x
        text: "Живых игроков: " + (dialog.settings.menuPlayers - dialog.settings.menuBots) +
              ". Ботов: " + dialog.settings.menuBots + "."
        font.pixelSize: Theme.fontSizeExtraSmall
        color: palette.secondaryColor
        wrapMode: Text.Wrap
    }
    Button {
        objectName: "startGameButton"
        width: parent.width
        text: "Начать"
        enabled: dialog.settings.menuCanStart
        onClicked: dialog.startRequested()
    }
}
