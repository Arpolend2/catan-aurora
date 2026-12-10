import QtQuick 2.0
import Sailfish.Silica 1.0
import QtGraphicalEffects 1.0
import "Appearance.js" as Appearance

Page {
    id: settingsPage
    objectName: "settingsPage"
    allowedOrientations: Orientation.All
    property string linkError: ""

    function openLink(url) {
        linkError = Qt.openUrlExternally(url) ? "" : "Не удалось открыть ссылку."
    }

    SilicaFlickable {
        id: settingsScroll
        objectName: "settingsScroll"
        anchors.fill: parent
        contentHeight: settingsContent.height
        clip: true

        Column {
            id: settingsContent
            objectName: "settingsContent"
            width: parent.width

            PageHeader { title: "Настройки" }
            SectionHeader { text: "Оформление" }
            ComboBox {
                id: appearanceSelector
                objectName: "appearanceSelector"
                width: parent.width
                label: "Режим"
                currentIndex: game.appearanceMode
                menu: ContextMenu {
                    MenuItem { objectName: "appearanceNormal"; text: "Обычный"; onClicked: game.appearanceMode = 0 }
                    MenuItem { objectName: "appearanceNorth"; text: "Север"; onClicked: game.appearanceMode = 1 }
                    MenuItem { objectName: "appearanceSouth"; text: "Юг"; onClicked: game.appearanceMode = 2 }
                }
                Connections {
                    target: game
                    onAppearanceChanged: appearanceSelector.currentIndex = game.appearanceMode
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Меняются оформление и персонажи, в каждом режиме доступны свои уникальные карты."
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.Wrap
            }
            Label {
                objectName: "appearanceError"
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: game.appearanceError.length > 0
                text: game.appearanceError
                color: Theme.errorColor
                wrapMode: Text.Wrap
            }
            SectionHeader { text: "О приложении" }

            Item {
                id: about
                objectName: "aboutHeader"
                width: parent.width
                height: Math.max(appIcon.height, appDetails.height)
                Image {
                    id: appIcon
                    objectName: "aboutIcon"
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(Theme.dp(128), Math.max(0, parent.width -
                                    2 * Theme.horizontalPageMargin - Theme.paddingMedium) * 0.3)
                    height: width
                    source: "qrc:/images/app-icon.png"
                    fillMode: Image.PreserveAspectFit
                    layer.enabled: true
                    layer.effect: OpacityMask {
                        maskSource: Rectangle {
                            width: appIcon.width
                            height: appIcon.height
                            radius: width * 0.22
                            visible: false
                        }
                    }
                }
                Column {
                    id: appDetails
                    x: appIcon.x + appIcon.width + Theme.paddingMedium
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - x - Theme.horizontalPageMargin)
                    spacing: Theme.paddingSmall
                    Label {
                        objectName: "aboutVersion"
                        width: parent.width
                        text: "Колонизаторы " + Qt.application.version
                        wrapMode: Text.Wrap
                    }
                    Label {
                        objectName: "aboutDescription"
                        width: parent.width
                        text: "Настольная стратегия для Aurora OS: стройте " +
                              Appearance.villages(game.appearanceMode).toLowerCase() +
                              ", торгуйте ресурсами и исследуйте карты."
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        wrapMode: Text.Wrap
                    }
                }
            }

            BackgroundItem {
                objectName: "sourceRepository"
                property string url: "https://github.com/KaperD/HSE-C-Project--Settlers-of-Catan"
                width: parent.width
                onClicked: settingsPage.openLink(url)
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Репозиторий исходного проекта"
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    truncationMode: TruncationMode.Fade
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Лицензия порта: GNU GPL 3.0."
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.Wrap
            }

            SectionHeader { text: "Что нового" }
            Label {
                objectName: "releaseNotes"
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "• Локальные партии и соперники-боты.\n• Морские карты, корабли, пираты и " +
                      Appearance.mapNames(game.appearanceMode)[Appearance.mapNames(game.appearanceMode).length - 1].toLowerCase() +
                      ".\n• Конструктор карт и автоматическое сохранение."
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.Wrap
            }

            SectionHeader { text: "Использованные материалы и сторонние компоненты" }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Игровая модель и исходные графические ресурсы основаны на проекте KaperD. " +
                      "При разработке собственных ботов изучены подходы Catanatron и Catan Coach. " +
                      "Интерфейс использует компоненты Qt Quick, Sailfish Silica и Aurora Controls."
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.Wrap
            }
            Repeater {
                model: [
                    { name: "Исходный проект «Колонизаторы»", url: "https://github.com/KaperD/HSE-C-Project--Settlers-of-Catan" },
                    { name: "Qt и Qt Quick", url: "https://doc.qt.io/qt-5/qtquick-index.html" },
                    { name: "Sailfish Silica", url: "https://sailfishos.org/develop/docs/silica/" },
                    { name: "Aurora Controls", url: "https://developer.auroraos.ru/doc/software_development/guides/qml" },
                    { name: "Catanatron", url: "https://github.com/bcollazo/catanatron" },
                    { name: "Catan Coach", url: "https://github.com/rhayenga/ML-Game-Theory-Strategy-Game-Engine" },
                    { name: "Правила настольной игры (PDF)", url: "https://www.mosigra.ru/download/rules/catan-rules.pdf" }
                ]
                delegate: BackgroundItem {
                    objectName: "componentLink" + index
                    property string url: modelData.url
                    width: parent.width
                    onClicked: settingsPage.openLink(url)
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                        color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                        truncationMode: TruncationMode.Fade
                    }
                }
            }
            Label {
                objectName: "linkError"
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: settingsPage.linkError.length > 0
                text: settingsPage.linkError
                color: Theme.errorColor
                wrapMode: Text.Wrap
            }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
