QT += core gui testlib

CONFIG += c++17 testcase console
TARGET = nexus_tests
TEMPLATE = app

INCLUDEPATH += ../src
HEADERS += ../src/settings.h ../src/theme.h ../src/translator.h
SOURCES += nexus_tests.cpp ../src/settings.cpp ../src/theme.cpp ../src/translator.cpp
