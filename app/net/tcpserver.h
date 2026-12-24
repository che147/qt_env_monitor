#ifndef TCPSERVER_H
#define TCPSERVER_H

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>
#include <QtGlobal>

class QTcpServer;
class QTcpSocket;
class QTimer;

// 设备状态快照（供界面层展示与阈值/自动调节逻辑读取）
struct DeviceState {
    QString id;
    QString name;
    bool online = false;
    bool hasTelemetry = false;
    double temperature = 0.0;
    double humidity = 0.0;
    double light = 0.0;
    bool fanOn = false;
    bool lightOn = false;
    qint64 lastSeenMs = 0;
};

// 通信接入层：监听本机 TCP，解析设备上行报文，维护设备在线状态，
// 下发控制命令并处理后应答、超时重发与断线/心跳离线。
class TcpServer : public QObject
{
    Q_OBJECT
public:
    explicit TcpServer(QObject *parent = nullptr);
    ~TcpServer() override;

    bool listen(quint16 port = 9527);
    void stop();
    quint16 serverPort() const;
    bool isListening() const;

    QVector<DeviceState> devices() const;
    bool hasPendingCommand(const QString &deviceId, const QString &command) const;

    // 下发控制命令；设备离线时直接失败并返回 false
    bool sendControl(const QString &deviceId, const QString &command, const QJsonObject &params);

signals:
    void telemetryReceived(const QString &deviceId, double temperature, double humidity, double light,
                           qint64 timestampMs);
    void deviceUpdated(const QString &deviceId);
    void deviceOnlineChanged(const QString &deviceId, bool online, const QString &reason);
    void commandSent(qint64 seq, const QString &deviceId, const QString &command,
                     const QString &paramsJson, qint64 timestampMs);
    // status: ok / error / timeout / offline
    void commandFinished(qint64 seq, const QString &deviceId, const QString &command,
                         const QString &paramsJson, const QString &status, const QString &detail,
                         qint64 timestampMs);
    void logEntry(const QString &time, const QString &direction, const QString &device,
                  const QString &type, const QString &summary, const QString &raw);
    void serverError(const QString &message);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();
    void onWatchdog();

private:
    struct ClientSession {
        QTcpSocket *socket = nullptr;
        QByteArray buffer;
        QString deviceId;
    };
    struct PendingCommand {
        qint64 seq = 0;
        QString deviceId;
        QString command;
        QJsonObject params;
        int retries = 0;
        QTimer *timer = nullptr;
        QString paramsJson;
    };

    void handleLine(ClientSession *session, const QByteArray &line);
    void handleHello(ClientSession *session, const QJsonObject &object);
    void handleTelemetry(ClientSession *session, const QJsonObject &object);
    void handleHeartbeat(ClientSession *session, const QJsonObject &object);
    void handleOffline(ClientSession *session, const QJsonObject &object);
    void handleAck(ClientSession *session, const QJsonObject &object);

    ClientSession *sessionForDevice(const QString &deviceId) const;
    void markOffline(const QString &deviceId, const QString &reason);
    void failPendingForDevice(const QString &deviceId, const QString &reason, const QString &status);
    void onCommandTimeout(qint64 seq);
    void finishCommand(qint64 seq, const QString &status, const QString &detail);

    bool sendJson(const ClientSession *session, const QJsonObject &object);
    void log(const QString &direction, const QString &device, const QString &type,
             const QString &summary, const QString &raw = QString());

    QTcpServer *m_server = nullptr;
    QTimer *m_watchdog = nullptr;
    QHash<QString, DeviceState> m_devices;
    QHash<QTcpSocket *, ClientSession *> m_clients;
    QHash<QString, ClientSession *> m_deviceSessions;
    QHash<QString, qint64> m_lastSeq;
    QHash<qint64, PendingCommand *> m_pending;
    qint64 m_nextSeq = 1;
};

#endif // TCPSERVER_H
