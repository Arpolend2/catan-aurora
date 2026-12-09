import QtQuick 2.0
import Sailfish.Silica 1.0
import Aurora.Controls 1.0 as Aurora

Aurora.PopupMenu {
    id: menu
    property string menuHeaderText
    property real targetMenuHeight: Theme.dp(360)
    property Item viewportItem
    property bool _shown
    readonly property real fixedMenuHeight: Math.min(targetMenuHeight,
                                                    Math.max(Theme.dp(72), viewportItem
                                                        ? viewportItem.height - Theme.dp(96)
                                                        : targetMenuHeight))
    property var _openFitTimer: Timer {
        interval: 0
        onTriggered: {
            if (!menu.opened || !menu._currentPage)
                return
            menu._fitCollapsed()
            menu._currentPage._defaultState()
        }
    }

    preferredHeight: fixedMenuHeight
    implicitHeight: fixedMenuHeight
    contentHeight: fixedMenuHeight
    headerText: implicitHeight < Theme.dp(180) ? "" : menuHeaderText

    function _fitCollapsed() {
        if (_shown)
            _collapsedHeight = fixedMenuHeight
    }

    onAboutToShow: {
        _shown = true
        _fitCollapsed()
    }
    onOpened: _openFitTimer.restart()
    onClosed: _shown = false
    onPreferredHeightChanged: _fitCollapsed()
    onImplicitHeightChanged: _fitCollapsed()
}
