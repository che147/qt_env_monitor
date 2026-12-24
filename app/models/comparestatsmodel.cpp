#include "comparestatsmodel.h"

#include <QFont>

CompareStatsModel::CompareStatsModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void CompareStatsModel::setRows(const QVector<CompareStatRow> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int CompareStatsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int CompareStatsModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant CompareStatsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const CompareStatRow &row = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case RoomColumn:
            return row.roomName;
        case CurrentColumn:
            return row.sampleCount > 0 ? row.current : QStringLiteral("--");
        case MinColumn:
            return row.sampleCount > 0 ? row.minimum : QStringLiteral("--");
        case MaxColumn:
            return row.sampleCount > 0 ? row.maximum : QStringLiteral("--");
        case AvgColumn:
            return row.sampleCount > 0 ? row.average : QStringLiteral("--");
        case CountColumn:
            return row.sampleCount;
        default:
            return QVariant();
        }
    }

    if (role == Qt::TextAlignmentRole) {
        return QVariant(index.column() == RoomColumn ? (Qt::AlignVCenter | Qt::AlignLeft)
                                                     : Qt::AlignCenter);
    }

    if (role == Qt::ForegroundRole) {
        if (index.column() == RoomColumn) {
            return row.color;
        }
        if (index.column() == CurrentColumn && row.sampleCount > 0) {
            return row.color;
        }
    }

    if (role == Qt::FontRole && (index.column() == RoomColumn || index.column() == CurrentColumn)) {
        QFont font;
        font.setBold(true);
        return font;
    }

    return QVariant();
}

QVariant CompareStatsModel::headerData(int section, Qt::Orientation orientation, int role) const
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
    case CurrentColumn:
        return QStringLiteral("当前值");
    case MinColumn:
        return QStringLiteral("最小值");
    case MaxColumn:
        return QStringLiteral("最大值");
    case AvgColumn:
        return QStringLiteral("平均值");
    case CountColumn:
        return QStringLiteral("采样点数");
    default:
        return QVariant();
    }
}
