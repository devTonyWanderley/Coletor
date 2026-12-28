CONFIG += c++20
TEMPLATE = app
TARGET = Coletor

QT += widgets

INCLUDEPATH += \
    $$PWD \
    $$PWD/COM \
    $$PWD/INTERFACE \
    $$PWD/NUCLEO \
    $$PWD/PROTOCOLO

HEADERS += \
    COM/porta_serial.hpp \
    COM/serial.hpp \
    COM/serial_coletor.hpp \
    NUCLEO/ponte.hpp \
    NUCLEO/topog.hpp \
    PROTOCOLO/geodetic.hpp \
    PROTOCOLO/leica.hpp \
    PROTOCOLO/observacao_gd5.hpp \
    PROTOCOLO/ponte_gd5.hpp \
    PROTOCOLO/gd5_coleta.hpp

SOURCES += \
    main.cpp \
    COM/porta_serial_android.cpp \
    COM/serial_android.cpp \
    COM/serial_coletor.cpp \
    NUCLEO/ponte.cpp \
    NUCLEO/topog.cpp \
    PROTOCOLO/geodetic.cpp \
    PROTOCOLO/leica.cpp \
    PROTOCOLO/gd5_coleta.cpp

ANDROID_ABIS = arm64-v8a
QT_ANDROID_PACKAGE_NAME = br.com.topodxf.coletor
ANDROID_PACKAGE_SOURCE_DIR = $$PWD/android

DISTFILES += \
    android/AndroidManifest.xml \
    android/build.gradle \
    android/res/values/libs.xml \
    android/res/xml/qtprovider_paths.xml
