#include "thresholdtablemodel.h"

#include <QColor>

ThresholdTableModel::ThresholdTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void ThresholdTableModel::setRows(const QVector<ThresholdRow> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

const ThresholdRow *ThresholdTableModel::rowAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return nullptr;
    }
    return &m_rows.at(row);
}

int ThresholdTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int ThresholdTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant ThresholdTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const ThresholdRow &row = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case RoomColumn:
            return row.deviceName;
        case SensorColumn:
            return row.sensorName;
        case LowColumn:
            return QStringLiteral("%1 %2").arg(row.low, 0, 'f', 1).arg(ThresholdService::sensorUnit(row.sensor));
        case HighColumn:
            return QStringLiteral("%1 %2").arg(row.high, 0, 'f', 1).arg(ThresholdService::sensorUnit(row.sensor));
        default:
            break;
        }
    }

    if (role == Qt::TextAlignmentRole) {
        return QVariant(index.column() == RoomColumn ? (Qt::AlignVCenter | Qt::AlignLeft)
                                                     : Qt::AlignCenter);
    }

    if (role == Qt::ForegroundRole && index.column() == SensorColumn) {
        if (row.sensor == QLatin1String("temperature")) {
            return QColor(QStringLiteral("#dc2626"));
        }
        if (row.sensor == QLatin1String("humidity")) {
            return QColor(QStringLiteral("#2563eb"));
        }
        return QColor(QStringLiteral("#b45309"));
    }

    return QVariant();
}

QVariant ThresholdTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::TextAlignmentRole) {
        return QVariant(Qt::AlignCenter);
    }
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case RoomColumn:
        return QStringLiteral("房间节点");
    case SensorColumn:
        return QStringLiteral("监测项");
    case LowColumn:
        return QStringLiteral("下限");
    case HighColumn:
        return QStringLiteral("上限");
    default:
        return QVariant();
    }
}
