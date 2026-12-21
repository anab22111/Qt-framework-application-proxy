QT -= gui
QT += core network

CONFIG += c++17 console
CONFIG -= app_bundle

INCLUDEPATH += ../Common

SOURCES += \
        main.cpp \
        proxy.cpp

HEADERS += \
        proxy.h \
        ../Common/protocol.h