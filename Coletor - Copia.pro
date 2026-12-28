CONFIG += c++20
TEMPLATE = app
TARGET = Coletor

INCLUDEPATH += $$PWD

HEADERS += \
    COM/porta_serial.hpp \
    COM/serial.hpp \
    COM/serial_coletor.hpp \
    NUCLEO/ponte.hpp \
    PROTOCOLO/geodetic.hpp \
    PROTOCOLO/observacao_gd5.hpp \
    PROTOCOLO/ponte_gd5.hpp \
    PROTOCOLO/gd5_coleta.hpp

SOURCES += \
    COM/porta_serial_android.cpp \
    COM/serial_coletor.cpp \
    NUCLEO/ponte.cpp \
    PROTOCOLO/geodetic.cpp \
    main.cpp \
    PROTOCOLO/gd5_coleta.cpp

win32 {
    QT -= gui
    CONFIG += console
    CONFIG -= app_bundle
    SOURCES += COM/serial_win.cpp
}

android {
    QT += widgets
    ANDROID_ABIS = arm64-v8a
    QT_ANDROID_PACKAGE_NAME = br.com.topodxf.coletor
    SOURCES += COM/serial_android.cpp
}

DISTFILES += \
    android/AndroidManifest.xml \
    android/build.gradle \
    android/res/values/libs.xml \
    android/res/xml/qtprovider_paths.xml

contains(ANDROID_TARGET_ARCH,arm64-v8a) {
    ANDROID_PACKAGE_SOURCE_DIR = \
        $$PWD/android
}
