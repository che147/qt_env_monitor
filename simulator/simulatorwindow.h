#ifndef SIMULATORWINDOW_H
#define SIMULATORWINDOW_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <QWidget>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTcpSocket;
class QTimer;

// 设备模拟器：独立 exe，为三个房间节点各建立一个真实 TCP 连接（默认 127.0.0.1:9527），
// 周期上报温湿光遥测与心跳，处理控制命令并应答报文。
class SimulatorWindow : public QWidget
{
    Q_OBJECT
public:
    explicit SimulatorWindow(QWidget *parent = nullptr);

    // 供 --autoconnect 参数或自动化演示调用：连接默认地址 127.0.0.1:9527
    void startAutoConnect();

private:
    struct Room {
        QString id;
        QString name;
        QCheckBox *online = nullptr;
        QDoubleSpinBox *temperature = nullptr;
        QDoubleSpinBox *humidity = nullptr;
        QSpinBox *light = nullptr;
        QLabel *fanState = nullptr;
        QLabel *lightState = nullptr;
        QTcpSocket *socket = nullptr;
        QByteArray buffer;
        bool everConnected = false;
        qint64 telemetrySeq = 0;
        qint64 heartbeatSeq = 0;
        bool fanOn = false;
        bool lightOn = false;
    };

    void buildUi();
    QWidget *buildRoomGroup(Room &room);
    Room *findRoom(const QString &deviceId);
    void updateConnectionStatus();
    void appendLog(const QString &text);
    void applyRoomLabels(Room &room);

    void onConnectClicked();
    void onDisconnectClicked();
    void onRoomConnected(Room *room);
    void onRoomDisconnected(Room *room);
    void onRoomError(Room *room);
    void onRoomReadyRead(Room *room);
    void onRoomOnlineToggled(const QString &deviceId, bool checked);
    void onTick();

    void handleLine(Room *room, const QByteArray &line);
    void handleControl(Room *room, const QJsonObject &object);
    bool sendJson(Room &room, const QJsonObject &object);
    void sendHello(Room &room);
    void sendTelemetry(Room &room, double temperature, double humidity, int light);
    void sendHeartbeat(Room &room);
    void sendOffline(Room &room);

    QTimer *m_timer = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QPushButton *m_connectButton = nullptr;
    QPushButton *m_disconnectButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QSpinBox *m_intervalSpin = nullptr;
    QCheckBox *m_jitterCheck = nullptr;
    QCheckBox *m_ackCheck = nullptr;
    QCheckBox *m_pauseCheck = nullptr;
    QPushButton *m_overheatButton = nullptr;
    QPushButton *m_restoreButton = nullptr;
    QPlainTextEdit *m_logView = nullptr;

    QVector<Room> m_rooms;
    int m_tickCount = 0;
};

#endif // SIMULATORWINDOW_H
