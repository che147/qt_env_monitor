#include "protocol.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace Protocol {

namespace {

bool readNumberField(const QJsonObject &object, const QString &key, double *out, QString *error)
{
    const QJsonValue value = object.value(key);
    if (!value.isDouble()) {
        if (error) {
            *error = QStringLiteral("字段 %1 缺失或不是数值").arg(key);
        }
        return false;
    }
    *out = value.toDouble();
    return true;
}

bool readStringField(const QJsonObject &object, const QString &key, QString *out, QString *error)
{
    const QJsonValue value = object.value(key);
    if (!value.isString()) {
        if (error) {
            *error = QStringLiteral("字段 %1 缺失或不是字符串").arg(key);
        }
        return false;
    }
    *out = value.toString();
    return true;
}

bool readSeqField(const QJsonObject &object, qint64 *out, QString *error)
{
    const QJsonValue value = object.value(QStringLiteral("seq"));
    if (!value.isDouble()) {
        if (error) {
            *error = QStringLiteral("字段 seq 缺失或不是数值");
        }
        return false;
    }
    *out = static_cast<qint64>(value.toDouble());
    return true;
}

} // namespace

QVector<DeviceInfo> defaultDevices()
{
    return {
        {QStringLiteral("living"), QStringLiteral("客厅")},
        {QStringLiteral("bedroom"), QStringLiteral("卧室")},
        {QStringLiteral("study"), QStringLiteral("书房")},
    };
}

QStringList deviceIds()
{
    QStringList ids;
    const auto devices = defaultDevices();
    for (const auto &device : devices) {
        ids << device.id;
    }
    return ids;
}

bool isKnownDevice(const QString &deviceId)
{
    const auto devices = defaultDevices();
    for (const auto &device : devices) {
        if (device.id == deviceId) {
            return true;
        }
    }
    return false;
}

QString deviceName(const QString &deviceId)
{
    const auto devices = defaultDevices();
    for (const auto &device : devices) {
        if (device.id == deviceId) {
            return device.name;
        }
    }
    return deviceId;
}

QByteArray encodeLine(const QJsonObject &object)
{
    QByteArray line = QJsonDocument(object).toJson(QJsonDocument::Compact);
    line.append('\n');
    return line;
}

bool decodeLine(const QByteArray &line, QJsonObject *object, QString *error)
{
    const QByteArray trimmed = line.trimmed();
    if (trimmed.isEmpty()) {
        if (error) {
            *error = QStringLiteral("空报文");
        }
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(trimmed, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("JSON 解析失败：%1").arg(parseError.errorString());
        }
        return false;
    }
    if (!document.isObject()) {
        if (error) {
            *error = QStringLiteral("报文顶层必须是 JSON 对象");
        }
        return false;
    }

    const QJsonObject parsed = document.object();
    QString type;
    QString deviceId;
    QString fieldError;
    if (!readStringField(parsed, QStringLiteral("type"), &type, &fieldError) || type.isEmpty()) {
        if (error) {
            *error = fieldError.isEmpty() ? QStringLiteral("缺少 type 字段") : fieldError;
        }
        return false;
    }
    if (!readStringField(parsed, QStringLiteral("device_id"), &deviceId, &fieldError) || deviceId.isEmpty()) {
        if (error) {
            *error = fieldError.isEmpty() ? QStringLiteral("缺少 device_id 字段") : fieldError;
        }
        return false;
    }
    if (!parsed.value(QStringLiteral("timestamp")).isDouble()) {
        if (error) {
            *error = QStringLiteral("字段 timestamp 缺失或不是数值");
        }
        return false;
    }
    if (parsed.contains(QStringLiteral("seq")) && !parsed.value(QStringLiteral("seq")).isDouble()) {
        if (error) {
            *error = QStringLiteral("字段 seq 类型错误");
        }
        return false;
    }

    if (object) {
        *object = parsed;
    }
    return true;
}

QJsonObject makeHello(const QString &deviceId, qint64 timestampMs)
{
    QJsonObject data;
    data.insert(QStringLiteral("name"), deviceName(deviceId));
    data.insert(QStringLiteral("version"), QStringLiteral("sim-1.0"));
    return QJsonObject{
        {QStringLiteral("type"), QString::fromLatin1(Type::Hello)},
        {QStringLiteral("device_id"), deviceId},
        {QStringLiteral("seq"), 1},
        {QStringLiteral("timestamp"), static_cast<double>(timestampMs)},
        {QStringLiteral("data"), data},
    };
}

QJsonObject makeTelemetry(const QString &deviceId, qint64 seq, qint64 timestampMs,
                          double temperature, double humidity, double light)
{
    QJsonObject data;
    data.insert(QStringLiteral("temperature"), temperature);
    data.insert(QStringLiteral("humidity"), humidity);
    data.insert(QStringLiteral("light"), light);
    return QJsonObject{
        {QStringLiteral("type"), QString::fromLatin1(Type::Telemetry)},
        {QStringLiteral("device_id"), deviceId},
        {QStringLiteral("seq"), static_cast<double>(seq)},
        {QStringLiteral("timestamp"), static_cast<double>(timestampMs)},
        {QStringLiteral("data"), data},
    };
}

QJsonObject makeHeartbeat(const QString &deviceId, qint64 seq, qint64 timestampMs)
{
    return QJsonObject{
        {QStringLiteral("type"), QString::fromLatin1(Type::Heartbeat)},
        {QStringLiteral("device_id"), deviceId},
        {QStringLiteral("seq"), static_cast<double>(seq)},
        {QStringLiteral("timestamp"), static_cast<double>(timestampMs)},
    };
}

QJsonObject makeOffline(const QString &deviceId, qint64 seq, qint64 timestampMs)
{
    return QJsonObject{
        {QStringLiteral("type"), QString::fromLatin1(Type::Offline)},
        {QStringLiteral("device_id"), deviceId},
        {QStringLiteral("seq"), static_cast<double>(seq)},
        {QStringLiteral("timestamp"), static_cast<double>(timestampMs)},
    };
}

QJsonObject makeControl(const QString &deviceId, qint64 seq, qint64 timestampMs,
                        const QString &command, const QJsonObject &params)
{
    return QJsonObject{
        {QStringLiteral("type"), QString::fromLatin1(Type::Control)},
        {QStringLiteral("device_id"), deviceId},
        {QStringLiteral("seq"), static_cast<double>(seq)},
        {QStringLiteral("timestamp"), static_cast<double>(timestampMs)},
        {QStringLiteral("command"), command},
        {QStringLiteral("params"), params},
    };
}

QJsonObject makeAck(const QString &deviceId, qint64 seq, qint64 timestampMs,
                    const QString &command, bool ok, const QString &detail)
{
    return QJsonObject{
        {QStringLiteral("type"), QString::fromLatin1(Type::Ack)},
        {QStringLiteral("device_id"), deviceId},
        {QStringLiteral("seq"), static_cast<double>(seq)},
        {QStringLiteral("timestamp"), static_cast<double>(timestampMs)},
        {QStringLiteral("command"), command},
        {QStringLiteral("status"), ok ? QStringLiteral("ok") : QStringLiteral("error")},
        {QStringLiteral("detail"), detail},
    };
}

bool parseTelemetry(const QJsonObject &object, QString *deviceId, qint64 *seq, qint64 *timestamp,
                    TelemetryPayload *payload, QString *error)
{
    QString localDeviceId;
    qint64 localSeq = 0;
    qint64 localTimestamp = 0;
    if (!readStringField(object, QStringLiteral("device_id"), &localDeviceId, error)) {
        return false;
    }
    if (!readSeqField(object, &localSeq, error)) {
        return false;
    }
    double tsValue = 0.0;
    if (!readNumberField(object, QStringLiteral("timestamp"), &tsValue, error)) {
        return false;
    }
    const QJsonValue dataValue = object.value(QStringLiteral("data"));
    if (!dataValue.isObject()) {
        if (error) {
            *error = QStringLiteral("遥测报文缺少 data 对象");
        }
        return false;
    }
    const QJsonObject data = dataValue.toObject();
    TelemetryPayload localPayload;
    if (!readNumberField(data, QStringLiteral("temperature"), &localPayload.temperature, error)
        || !readNumberField(data, QStringLiteral("humidity"), &localPayload.humidity, error)
        || !readNumberField(data, QStringLiteral("light"), &localPayload.light, error)) {
        return false;
    }
    if (localPayload.temperature < -50.0 || localPayload.temperature > 100.0) {
        if (error) {
            *error = QStringLiteral("温度超出合理范围（-50 ~ 100 ℃）");
        }
        return false;
    }
    if (localPayload.humidity < 0.0 || localPayload.humidity > 100.0) {
        if (error) {
            *error = QStringLiteral("湿度超出合理范围（0 ~ 100 %）");
        }
        return false;
    }
    if (localPayload.light < 0.0 || localPayload.light > 200000.0) {
        if (error) {
            *error = QStringLiteral("光照超出合理范围（0 ~ 200000 lx）");
        }
        return false;
    }

    if (deviceId) {
        *deviceId = localDeviceId;
    }
    if (seq) {
        *seq = localSeq;
    }
    if (timestamp) {
        *timestamp = static_cast<qint64>(tsValue);
    }
    if (payload) {
        *payload = localPayload;
    }
    return true;
}

bool parseControl(const QJsonObject &object, QString *deviceId, qint64 *seq, qint64 *timestamp,
                  QString *command, QJsonObject *params, QString *error)
{
    QString localDeviceId;
    QString localCommand;
    qint64 localSeq = 0;
    double tsValue = 0.0;
    if (!readStringField(object, QStringLiteral("device_id"), &localDeviceId, error)) {
        return false;
    }
    if (!readSeqField(object, &localSeq, error)) {
        return false;
    }
    if (!readNumberField(object, QStringLiteral("timestamp"), &tsValue, error)) {
        return false;
    }
    if (!readStringField(object, QStringLiteral("command"), &localCommand, error) || localCommand.isEmpty()) {
        if (error && error->isEmpty()) {
            *error = QStringLiteral("控制命令缺少 command 字段");
        }
        return false;
    }
    QJsonObject localParams;
    if (object.contains(QStringLiteral("params"))) {
        if (!object.value(QStringLiteral("params")).isObject()) {
            if (error) {
                *error = QStringLiteral("params 字段必须是 JSON 对象");
            }
            return false;
        }
        localParams = object.value(QStringLiteral("params")).toObject();
    }

    if (deviceId) {
        *deviceId = localDeviceId;
    }
    if (seq) {
        *seq = localSeq;
    }
    if (timestamp) {
        *timestamp = static_cast<qint64>(tsValue);
    }
    if (command) {
        *command = localCommand;
    }
    if (params) {
        *params = localParams;
    }
    return true;
}

bool parseAck(const QJsonObject &object, QString *deviceId, qint64 *seq, qint64 *timestamp,
              QString *command, bool *ok, QString *detail, QString *error)
{
    QString localDeviceId;
    QString localCommand;
    QString status;
    qint64 localSeq = 0;
    double tsValue = 0.0;
    if (!readStringField(object, QStringLiteral("device_id"), &localDeviceId, error)) {
        return false;
    }
    if (!readSeqField(object, &localSeq, error)) {
        return false;
    }
    if (!readNumberField(object, QStringLiteral("timestamp"), &tsValue, error)) {
        return false;
    }
    if (!readStringField(object, QStringLiteral("command"), &localCommand, error)) {
        return false;
    }
    if (!readStringField(object, QStringLiteral("status"), &status, error)) {
        return false;
    }
    if (status != QLatin1String("ok") && status != QLatin1String("error")) {
        if (error) {
            *error = QStringLiteral("应答 status 只能为 ok 或 error");
        }
        return false;
    }

    if (deviceId) {
        *deviceId = localDeviceId;
    }
    if (seq) {
        *seq = localSeq;
    }
    if (timestamp) {
        *timestamp = static_cast<qint64>(tsValue);
    }
    if (command) {
        *command = localCommand;
    }
    if (ok) {
        *ok = (status == QLatin1String("ok"));
    }
    if (detail) {
        *detail = object.value(QStringLiteral("detail")).toString();
    }
    return true;
}

QString formatTimestamp(qint64 timestampMs)
{
    return QDateTime::fromMSecsSinceEpoch(timestampMs).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QString formatLogTime(qint64 timestampMs)
{
    return QDateTime::fromMSecsSinceEpoch(timestampMs).toString(QStringLiteral("HH:mm:ss"));
}

} // namespace Protocol
