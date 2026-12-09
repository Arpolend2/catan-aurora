TARGET = ru.arpolend.catan

CONFIG += \
    c++17 \
    link_pkgconfig \
    auroraapp

QT += core gui quick concurrent

AURORAAPP_ICONS = 86x86 108x108 128x128 172x172

INCLUDEPATH += \
    Model \
    Utility

HEADERS += \
    GameBridge.h \
    MapEditor.h \
    Model/Board.h \
    Model/BoardTopology.h \
    Utility/random.h

SOURCES += \
    main.cpp \
    GameBridge.cpp \
    MapEditor.cpp \
    Model/Board.cpp \
    Model/BoardTopology.cpp \
    Utility/random.cpp

RESOURCES += \
    catan.qrc

OTHER_FILES += \
    desktop_main.cpp \
    qml/catan.qml \
    qml/AppCover.qml \
    qml/MapEditor.qml \
    qml/NewGameMenu.qml \
    qml/RightMenu.qml \
    qml/PromoBoard.qml \
    qml/SettingsPage.qml \
    ru.arpolend.catan.desktop \
    LICENSE \
    README.md
