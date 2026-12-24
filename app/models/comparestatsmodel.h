#ifndef COMPARESTATSMODEL_H
#define COMPARESTATSMODEL_H

#include <QAbstractTableModel>
#include <QColor>
#include <QString>
#include <QVector>

struct CompareStatRow {
    QString roomId;
    QString roomName;
    QColor color;
    QString current;
    QString minimum;
    QString maximum;
    QString average;
    int sampleCount = 0;
};

// 多房间对比页的统计表模型：展示各房间当前值、最小、最大、平均值与样本数。
class CompareStatsModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column { RoomColumn = 0, CurrentColumn, MinColumn, MaxColumn, AvgColumn, CountColumn, ColumnCount };

    explicit CompareStatsModel(QObject *parent = nullptr);

    void setRows(const QVector<CompareStatRow> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QVector<CompareStatRow> m_rows;
};

#endif // COMPARESTATSMODEL_H
