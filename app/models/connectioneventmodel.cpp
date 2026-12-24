#include "connectioneventmodel.h"

#include <QColor>
#include <QFont>

ConnectionEventModel::ConnectionEventModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void ConnectionEventModel::appendRow(const ConnectionEventRow &row)
{
    if (m_rows.size() >= 500) {
        beginRemoveRows(QModelIndex(), 0, 0);
        m_rows.removeFirst();
        endRemoveRows();
    }
    const int last = m_rows.size();
    beginInsertRows(QModelIndex(), last, last);
    m_rows.append(row);
    endInsertRows();
}

void ConnectionEventModel::clear()
{
    if (m_rows.isEmpty()) {
        return;
    }
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

int ConnectionEventModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int ConnectionEventModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant ConnectionEventModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const ConnectionEventRow &row = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case TimeColumn:
            return row.timeText;
        case DeviceColumn:
            return row.deviceName;
        case EventColumn:
            return row.eventType;
        case DetailColumn:
            return row.detail;
        default:
            return QVariant();
        }
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == TimeColumn || index.column() == DeviceColumn) {
            return QVariant(Qt::AlignCenter);
        }
        return QVariant(Qt::AlignVCenter | Qt::AlignLeft);
    }

    if (role == Qt::ForegroundRole && index.column() == EventColumn) {
        static const QStringList offlineWords = {
            QStringLiteral("离线"), QStringLiteral("断线"), QStringLiteral("超时"),
        };
        for (const QString &word : offlineWords) {
            if (row.eventType.contains(word)) {
                return QColor(QStringLiteral("#dc2626"));
            }
        }
        if (row.eventType.contains(QStringLiteral("恢复")) || row.eventType.contains(QStringLiteral("上线"))) {
            return QColor(QStringLiteral("#16a34a"));
        }
    }

    if (role == Qt::FontRole && index.column() == EventColumn) {
        QFont font;
        font.setBold(true);
        return font;
    }

    return QVariant();
}

QVariant ConnectionEventModel::headerData(int section, Qt::Orientation orientation, int role) const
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
    case DeviceColumn:
        return QStringLiteral("房间节点");
    case EventColumn:
        return QStringLiteral("事件");
    case DetailColumn:
        return QStringLiteral("说明");
    default:
        return QVariant();
    }
}
