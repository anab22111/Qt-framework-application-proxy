QT -= gui
QT += core network

CONFIG += c++17 console
CONFIG -= app_bundle

INCLUDEPATH += ../Common

SOURCES += \
    main.cpp \
    server.cpp

HEADERS += \
    server.h \
    server.h \
    ../Common/protocol.h

DEFINES += PROJECT_DIR=\\\"$$PWD\\\"

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target