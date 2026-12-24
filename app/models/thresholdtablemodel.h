#ifndef THRESHOLDTABLEMODEL_H
#define THRESHOLDTABLEMODEL_H

#include "../core/thresholdservice.h"

#include <QAbstractTableModel>
#include <QVector>

// 阈值配置表模型：展示三房间 × 三传感器的上下限配置。
class ThresholdTableModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { RoomColumn = 0, SensorColumn, LowColumn, HighColumn, ColumnCount };

    explicit ThresholdTableModel(QObject *parent = nullptr);

    void setRows(const QVector<ThresholdRow> &rows);
    const ThresholdRow *rowAt(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QVector<ThresholdRow> m_rows;
};

#endif // THRESHOLDTABLEMODEL_H
