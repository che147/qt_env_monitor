#ifndef THRESHOLDSERVICE_H
#define THRESHOLDSERVICE_H

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct ThresholdRange {
    double low = 0.0;
    double high = 0.0;
};

struct ThresholdRow {
    QString deviceId;
    QString deviceName;
    QString sensor;
    QString sensorName;
    double low = 0.0;
    double high = 0.0;
    QString updatedAt;
};

// 业务规则层：维护阈值缓存，供遥测处理、告警判断与阈值配置页使用。
class ThresholdService : public QObject
{
    Q_OBJECT
public:
    explicit ThresholdService(QObject *parent = nullptr);

    bool reload(QString *error = nullptr);
    bool save(const QString &deviceId, const QString &sensor, double low, double high,
              QString *error = nullptr);

    bool range(const QString &deviceId, const QString &sensor, ThresholdRange *out) const;
    // 返回 -1 低于下限，1 高于上限，0 正常；未配置阈值时返回 0
    int evaluate(const QString &deviceId, const QString &sensor, double value) const;

    QVector<ThresholdRow> rows() const;
    static QStringList sensors();
    static QString sensorDisplayName(const QString &sensor);
    static QString sensorUnit(const QString &sensor);

signals:
    void thresholdsChanged();

private:
    static QString makeKey(const QString &deviceId, const QString &sensor);

    QHash<QString, ThresholdRange> m_ranges;
};

#endif // THRESHOLDSERVICE_H
