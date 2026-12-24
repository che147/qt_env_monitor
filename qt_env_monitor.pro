# 《Qt 应用程序开发》课程设计
# 项目：室内环境监测与智能调节系统
# 顶层 subdirs 工程：包含主程序 envmonitor 与设备模拟器 simulator
TEMPLATE = subdirs
CONFIG += ordered

SUBDIRS += \
    app \
    simulator

app.file = app/app.pro
simulator.file = simulator/simulator.pro
