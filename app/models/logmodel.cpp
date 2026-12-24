#include "logmodel.h"

#include <QColor>
#include <QFont>

int LogModel::maxRows()
{
    return 1000;
}

LogModel::LogModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void LogModel::appendRow(const LogRow &row)
{
    if (m_rows.size() >= maxRows()) {
        beginRemoveRows(QModelIndex(), 0, 0);
        m_rows.removeFirst();
        endRemoveRows();
    }
    const int last = m_rows.size();
    beginInsertRows(QModelIndex(), last, last);
    m_rows.append(row);
    endInsertRows();
}

void LogModel::clear()
{
    if (m_rows.isEmpty()) {
        return;
    }
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int LogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const LogRow &row = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case TimeColumn:
            return row.time;
        case DirectionColumn:
            return row.direction;
        case DeviceColumn:
            return row.device;
        case TypeColumn:
            return row.type;
        case SummaryColumn:
            return row.summary;
        case RawColumn:
            return row.raw;
        default:
            return QVariant();
        }
    }

    if (role == Qt::ToolTipRole && (index.column() == SummaryColumn || index.column() == RawColumn)) {
        return index.column() == RawColumn && !row.raw.isEmpty() ? row.raw : row.summary;
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == TimeColumn || index.column() == DirectionColumn) {
            return QVariant(Qt::AlignCenter);
        }
        return QVariant(Qt::AlignVCenter | Qt::AlignLeft);
    }

    if (role == Qt::ForegroundRole) {
        if (index.column() == DirectionColumn) {
            if (row.direction == QLatin1String("上行")) {
                return QColor(QStringLiteral("#2563eb"));
            }
            if (row.direction == QLatin1String("下行")) {
                return QColor(QStringLiteral("#6d28d9"));
            }
            return QColor(QStringLiteral("#6b7280"));
        }
        static const QStringList warnWords = {
            QStringLiteral("告警"), QStringLiteral("超时"), QStringLiteral("离线"),
            QStringLiteral("错误"), QStringLiteral("非法"), QStringLiteral("拒绝"),
            QStringLiteral("失败"), QStringLiteral("异常"),
        };
        for (const QString &word : warnWords) {
            if (row.type.contains(word)) {
                return QColor(QStringLiteral("#dc2626"));
            }
        }
        if (row.type == QLatin1String("控制命令") || row.type == QLatin1String("命令重发")) {
            return QColor(QStringLiteral("#6d28d9"));
        }
    }

    if (role == Qt::FontRole && index.column() == TypeColumn) {
        QFont font;
        font.setBold(true);
        return font;
    }

    if (role == Qt::UserRole && index.column() == DirectionColumn) {
        return row.direction;
    }

    return QVariant();
}

QVariant LogModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::TextAlignmentRole) {
        return QVariant(Qt::AlignCenter);
    }
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case TimeColumn:
        return QStringLiteral("时间");
    case DirectionColumn:
        return QStringLiteral("方向");
    case DeviceColumn:
        return QStringLiteral("设备");
    case TypeColumn:
        return QStringLiteral("类型");
    case SummaryColumn:
        return QStringLiteral("说明");
    case RawColumn:
        return QStringLiteral("原始报文");
    default:
        return QVariant();
    }
}
