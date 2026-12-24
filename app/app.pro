# 主程序：室内环境监测与智能调节系统（Qt Widgets + TCP + SQLite + Qt Charts）
QT += core gui widgets network sql charts

TARGET = envmonitor
TEMPLATE = app
CONFIG += c++17

INCLUDEPATH += $$PWD/.. $$PWD $$PWD/../common
win32: LIBS += -ldwmapi

SOURCES += \
    main.cpp \
    ../common/protocol.cpp \
    core/database.cpp \
    core/databaseworker.cpp \
    core/thresholdservice.cpp \
    net/tcpserver.cpp \
    models/devicetablemodel.cpp \
    models/thresholdtablemodel.cpp \
    models/logmodel.cpp \
    models/comparestatsmodel.cpp \
    models/connectioneventmodel.cpp \
    ui/logindialog.cpp \
    ui/mainwindow.cpp \
    ui/monitorpage.cpp \
    ui/comparepage.cpp \
    ui/historypage.cpp \
    ui/thresholdpage.cpp \
    ui/connectionpage.cpp \
    ui/conntimelinewidget.cpp \
    ui/logpage.cpp

HEADERS += \
    ../common/protocol.h \
    core/database.h \
    core/databaseworker.h \
    core/thresholdservice.h \
    net/tcpserver.h \
    models/devicetablemodel.h \
    models/thresholdtablemodel.h \
    models/logmodel.h \
    models/comparestatsmodel.h \
    models/connectioneventmodel.h \
    ui/logindialog.h \
    ui/mainwindow.h \
    ui/monitorpage.h \
    ui/comparepage.h \
    ui/historypage.h \
    ui/thresholdpage.h \
    ui/connectionpage.h \
    ui/conntimelinewidget.h \
    ui/logpage.h
