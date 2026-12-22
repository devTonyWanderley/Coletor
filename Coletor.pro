CONFIG += c++20
TEMPLATE = app
TARGET = Coletor

INCLUDEPATH += $$PWD

HEADERS += \
    COM/serial.hpp \
    PROTOCOLO/ponte_gd5.hpp \
    PROTOCOLO/gd5_coleta.hpp

SOURCES += \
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
