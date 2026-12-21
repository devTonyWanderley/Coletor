QT -= gui
CONFIG += c++20 console
CONFIG -= app_bundle

TEMPLATE = app
TARGET = Coletor

INCLUDEPATH += $$PWD

HEADERS += \
    COM/serial.hpp \
    PROTOCOLO/ponte_gd5.hpp

SOURCES += \
    main.cpp

win32 {
    SOURCES += COM/serial_win.cpp
}

#android {
#    SOURCES += COM/serial_android.cpp
#}
