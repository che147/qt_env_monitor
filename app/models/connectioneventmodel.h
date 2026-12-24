#ifndef CONNECTIONEVENTMODEL_H
#define CONNECTIONEVENTMODEL_H

#include <QAbstractTableModel>
#include <QString>
#include <QVector>

struct ConnectionEventRow {
    QString timeText;
    QString deviceName;
    QString eventType;
    QString detail;
};

// 连接状态事件表模型：记录上线、离线、心跳超时、断线、恢复等连接状态迁移。
class ConnectionEventModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { TimeColumn = 0, DeviceColumn, EventColumn, DetailColumn, ColumnCount };

    explicit ConnectionEventModel(QObject *parent = nullptr);

    void appendRow(const ConnectionEventRow &row);
    void clear();

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QVector<ConnectionEventRow> m_rows;
};

#endif // CONNECTIONEVENTMODEL_H
