#ifndef LOGMODEL_H
#define LOGMODEL_H

#include <QAbstractTableModel>
#include <QVector>

struct LogRow {
    QString time;
    QString direction; // 上行 / 下行 / 系统
    QString device;
    QString type;
    QString summary;
    QString raw;
};

// 通信日志模型：内存中保留最近 1000 条收发与系统事件，配合 QSortFilterProxyModel 按方向过滤。
class LogModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { TimeColumn = 0, DirectionColumn, DeviceColumn, TypeColumn, SummaryColumn, RawColumn, ColumnCount };

    explicit LogModel(QObject *parent = nullptr);

    void appendRow(const LogRow &row);
    void clear();

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    static int maxRows();

private:
    QVector<LogRow> m_rows;
};

#endif // LOGMODEL_H
