#ifndef DEVICETABLEMODEL_H
#define DEVICETABLEMODEL_H

#include <QAbstractTableModel>
#include <QString>
#include <QVector>

// 设备实时快照（由主窗口根据 TcpServer 与阈值状态组装）
struct DeviceRow {
    QString id;
    QString name;
    bool online = false;
    bool hasTelemetry = false;
    double temperature = 0.0;
    double humidity = 0.0;
    double light = 0.0;
    bool fanOn = false;
    bool lightOn = false;
    int tempLevel = 0;  // -1 低于下限，1 高于上限，0 正常
    int humLevel = 0;
    int lightLevel = 0;
};

// 实时监控页的设备列表模型：QTableView 通过本模型展示三房间节点的状态与实时值。
class DeviceTableModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column {
        NameColumn = 0,
        StatusColumn,
        TemperatureColumn,
        HumidityColumn,
        LightColumn,
        FanColumn,
        LightStateColumn,
        ColumnCount
    };

    explicit DeviceTableModel(QObject *parent = nullptr);

    void setRows(const QVector<DeviceRow> &rows);
    QVector<DeviceRow> rows() const;
    QString deviceIdAt(int row) const;
    int rowOfDevice(const QString &deviceId) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QVector<DeviceRow> m_rows;
};

#endif // DEVICETABLEMODEL_H
