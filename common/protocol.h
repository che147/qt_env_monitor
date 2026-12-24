#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

// 通信协议：UTF-8 JSON，按行分隔（每条消息以 '\n' 结束）。
// 所有消息包含 type / device_id / seq / timestamp 字段，业务数据放在 data 或命令字段中。
namespace Protocol {

constexpr quint16 DefaultPort = 9527;
constexpr int AckTimeoutMs = 3000;      // 控制命令等待应答超时
constexpr int AckMaxRetries = 2;        // 超时后最多重发次数
constexpr int HeartbeatTimeoutMs = 6000; // 心跳/上报超时判定离线

namespace Type {
inline constexpr char Hello[] = "hello";         // 设备上线注册
inline constexpr char Telemetry[] = "telemetry"; // 遥测数据上报
inline constexpr char Heartbeat[] = "heartbeat"; // 心跳
inline constexpr char Offline[] = "offline";     // 设备主动离线
inline constexpr char Control[] = "control";     // Qt -> 设备 控制命令
inline constexpr char Ack[] = "ack";             // 设备 -> Qt 命令应答
} // namespace Type

namespace Command {
inline constexpr char SetFan[] = "set_fan";
inline constexpr char SetLight[] = "set_light";
} // namespace Command

struct DeviceInfo {
    QString id;
    QString name;
};

struct TelemetryPayload {
    double temperature = 0.0;
    double humidity = 0.0;
    double light = 0.0;
};

// 三个房间节点：客厅 / 卧室 / 书房
QVector<DeviceInfo> defaultDevices();
QStringList deviceIds();
bool isKnownDevice(const QString &deviceId);
QString deviceName(const QString &deviceId);

// 基础编解码
QByteArray encodeLine(const QJsonObject &object);
bool decodeLine(const QByteArray &line, QJsonObject *object, QString *error = nullptr);

// 消息构造
QJsonObject makeHello(const QString &deviceId, qint64 timestampMs);
QJsonObject makeTelemetry(const QString &deviceId, qint64 seq, qint64 timestampMs,
                          double temperature, double humidity, double light);
QJsonObject makeHeartbeat(const QString &deviceId, qint64 seq, qint64 timestampMs);
QJsonObject makeOffline(const QString &deviceId, qint64 seq, qint64 timestampMs);
QJsonObject makeControl(const QString &deviceId, qint64 seq, qint64 timestampMs,
                        const QString &command, const QJsonObject &params = QJsonObject());
QJsonObject makeAck(const QString &deviceId, qint64 seq, qint64 timestampMs,
                    const QString &command, bool ok, const QString &detail = QString());

// 分类型解析与字段校验
bool parseTelemetry(const QJsonObject &object, QString *deviceId, qint64 *seq, qint64 *timestamp,
                    TelemetryPayload *payload, QString *error = nullptr);
bool parseControl(const QJsonObject &object, QString *deviceId, qint64 *seq, qint64 *timestamp,
                  QString *command, QJsonObject *params, QString *error = nullptr);
bool parseAck(const QJsonObject &object, QString *deviceId, qint64 *seq, qint64 *timestamp,
              QString *command, bool *ok, QString *detail, QString *error = nullptr);

// 时间格式化工具
QString formatTimestamp(qint64 timestampMs);
QString formatLogTime(qint64 timestampMs);

} // namespace Protocol

#endif // PROTOCOL_H
