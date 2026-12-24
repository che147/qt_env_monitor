# 设备模拟器：独立可执行程序，通过本机 TCP 与主程序通信
QT += core gui widgets network

TARGET = simulator
TEMPLATE = app
CONFIG += c++17

INCLUDEPATH += $$PWD/.. $$PWD $$PWD/../common
win32: LIBS += -ldwmapi

SOURCES += \
    main.cpp \
    simulatorwindow.cpp \
    ../common/protocol.cpp

HEADERS += \
    simulatorwindow.h \
    ../common/protocol.h
