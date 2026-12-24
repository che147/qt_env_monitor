#include "thresholdservice.h"
#include "database.h"
#include "protocol.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

ThresholdService::ThresholdService(QObject *parent)
    : QObject(parent)
{
}

QStringList ThresholdService::sensors()
{
    return {QStringLiteral("temperature"), QStringLiteral("humidity"), QStringLiteral("light")};
}

QString ThresholdService::sensorDisplayName(const QString &sensor)
{
    if (sensor == QLatin1String("temperature")) {
        return QStringLiteral("温度");
    }
    if (sensor == QLatin1String("humidity")) {
        return QStringLiteral("湿度");
    }
    if (sensor == QLatin1String("light")) {
        return QStringLiteral("光照");
    }
    return sensor;
}

QString ThresholdService::sensorUnit(const QString &sensor)
{
    if (sensor == QLatin1String("temperature")) {
        return QStringLiteral("℃");
    }
    if (sensor == QLatin1String("humidity")) {
        return QStringLiteral("%");
    }
    if (sensor == QLatin1String("light")) {
        return QStringLiteral("lx");
    }
    return QString();
}

QString ThresholdService::makeKey(const QString &deviceId, const QString &sensor)
{
    return deviceId + QLatin1Char('|') + sensor;
}

bool ThresholdService::reload(QString *error)
{
    QSqlDatabase db = QSqlDatabase::database(Database::mainConnectionName());
    if (!db.isOpen()) {
        if (error) {
            *error = QStringLiteral("数据库未打开");
        }
        return false;
    }
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT device_id, sensor, low, high FROM threshold_config"))) {
        if (error) {
            *error = QStringLiteral("读取阈值失败：%1").arg(query.lastError().text());
        }
        return false;
    }
    m_ranges.clear();
    while (query.next()) {
        ThresholdRange range;
        range.low = query.value(2).toDouble();
        range.high = query.value(3).toDouble();
        m_ranges.insert(makeKey(query.value(0).toString(), query.value(1).toString()), range);
    }
    emit thresholdsChanged();
    return true;
}

bool ThresholdService::save(const QString &deviceId, const QString &sensor, double low, double high,
                            QString *error)
{
    if (!Protocol::isKnownDevice(deviceId)) {
        if (error) {
            *error = QStringLiteral("未知设备：%1").arg(deviceId);
        }
        return false;
    }
    if (!sensors().contains(sensor)) {
        if (error) {
            *error = QStringLiteral("未知传感器：%1").arg(sensor);
        }
        return false;
    }
    if (low >= high) {
        if (error) {
            *error = QStringLiteral("下限必须小于上限");
        }
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(Database::mainConnectionName());
    if (!db.isOpen()) {
        if (error) {
            *error = QStringLiteral("数据库未打开");
        }
        return false;
    }
    const QString now = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "INSERT INTO threshold_config (device_id, sensor, low, high, updated_at)"
        " VALUES (?, ?, ?, ?, ?)"
        " ON CONFLICT(device_id, sensor) DO UPDATE SET"
        " low = excluded.low, high = excluded.high, updated_at = excluded.updated_at"));
    query.addBindValue(deviceId);
    query.addBindValue(sensor);
    query.addBindValue(low);
    query.addBindValue(high);
    query.addBindValue(now);
    if (!query.exec()) {
        if (error) {
            *error = QStringLiteral("保存阈值失败：%1").arg(query.lastError().text());
        }
        return false;
    }

    ThresholdRange range;
    range.low = low;
    range.high = high;
    m_ranges.insert(makeKey(deviceId, sensor), range);
    emit thresholdsChanged();
    return true;
}

bool ThresholdService::range(const QString &deviceId, const QString &sensor, ThresholdRange *out) const
{
    const auto it = m_ranges.constFind(makeKey(deviceId, sensor));
    if (it == m_ranges.constEnd()) {
        return false;
    }
    if (out) {
        *out = it.value();
    }
    return true;
}

int ThresholdService::evaluate(const QString &deviceId, const QString &sensor, double value) const
{
    const auto it = m_ranges.constFind(makeKey(deviceId, sensor));
    if (it == m_ranges.constEnd()) {
        return 0;
    }
    if (value < it.value().low) {
        return -1;
    }
    if (value > it.value().high) {
        return 1;
    }
    return 0;
}

QVector<ThresholdRow> ThresholdService::rows() const
{
    QVector<ThresholdRow> result;
    const auto devices = Protocol::defaultDevices();
    const QStringList sensorKeys = sensors();
    for (const auto &device : devices) {
        for (const QString &sensor : sensorKeys) {
            const auto it = m_ranges.constFind(makeKey(device.id, sensor));
            if (it == m_ranges.constEnd()) {
                continue;
            }
            ThresholdRow row;
            row.deviceId = device.id;
            row.deviceName = device.name;
            row.sensor = sensor;
            row.sensorName = sensorDisplayName(sensor);
            row.low = it.value().low;
            row.high = it.value().high;
            result.append(row);
        }
    }
    return result;
}
