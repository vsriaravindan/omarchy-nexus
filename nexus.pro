QT += core gui qml quick quickcontrols2 concurrent

CONFIG += c++17 release
TARGET = nexus
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/settings.h \
    src/shortcuts.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/settings.cpp \
    src/shortcuts.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
