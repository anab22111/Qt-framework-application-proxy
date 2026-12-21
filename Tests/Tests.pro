QT += testlib network
QT -= gui

CONFIG += qt console warn_on depend_includepath testcase c++17
CONFIG -= app_bundle

TEMPLATE = app

INCLUDEPATH += ../Common ../Server ../Proxy
DEFINES += PROJECT_DIR=\\\"$$PWD\\\"

HEADERS += \
    ../Common/protocol.h \
    ../Server/server.h \
    ../Proxy/proxy.h

SOURCES += \
    tst_test.cpp \
    ../Server/server.cpp \
    ../Proxy/proxy.cpp