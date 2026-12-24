#include "devicetablemodel.h"

#include <QColor>
#include <QFont>

namespace {

QVariant valueOrPlaceholder(bool online, bool hasTelemetry, double value)
{
    if (!online || !hasTelemetry) {
        return QStringLiteral("--");
    }
    return QString::number(value, 'f', 1);
}

QColor levelColor(int level)
{
    if (level > 0) {
        return QColor(QStringLiteral("#dc2626"));
    }
    if (level < 0) {
        return QColor(QStringLiteral("#2563eb"));
    }
    return QColor();
}

} // namespace

DeviceTableModel::DeviceTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void DeviceTableModel::setRows(const QVector<DeviceRow> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

QVector<DeviceRow> DeviceTableModel::rows() const
{
    return m_rows;
}

QString DeviceTableModel::deviceIdAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return QString();
    }
    return m_rows.at(row).id;
}

int DeviceTableModel::rowOfDevice(const QString &deviceId) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).id == deviceId) {
            return i;
        }
    }
    return -1;
}

int DeviceTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int DeviceTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DeviceTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const DeviceRow &row = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case NameColumn:
            return row.name;
        case StatusColumn:
            if (!row.online) {
                return QStringLiteral("离线");
            }
            return row.hasTelemetry ? QStringLiteral("在线") : QStringLiteral("在线（待上报）");
        case TemperatureColumn:
            return valueOrPlaceholder(row.online, row.hasTelemetry, row.temperature);
        case HumidityColumn:
            return valueOrPlaceholder(row.online, row.hasTelemetry, row.humidity);
        case LightColumn:
            return valueOrPlaceholder(row.online, row.hasTelemetry, row.light);
        case FanColumn:
            if (!row.online) {
                return QStringLiteral("--");
            }
            return row.fanOn ? QStringLiteral("运行") : QStringLiteral("关闭");
        case LightStateColumn:
            if (!row.online) {
                return QStringLiteral("--");
            }
            return row.lightOn ? QStringLiteral("开启") : QStringLiteral("关闭");
        default:
            break;
        }
    }

    if (role == Qt::TextAlignmentRole) {
        // 设备总览表所有列（房间节点、状态、数值等）统一居中显示
        return QVariant(Qt::AlignCenter);
    }

    if (role == Qt::ForegroundRole) {
        if (index.column() == StatusColumn) {
            return row.online ? QColor(QStringLiteral("#16a34a")) : QColor(QStringLiteral("#6b7280"));
        }
        if (index.column() == TemperatureColumn) {
            return levelColor(row.tempLevel);
        }
        if (index.column() == HumidityColumn) {
            return levelColor(row.humLevel);
        }
        if (index.column() == LightColumn) {
            return levelColor(row.lightLevel);
        }
        if (index.column() == FanColumn) {
            return row.online && row.fanOn ? QColor(QStringLiteral("#0f766e")) : QColor(QStringLiteral("#6b7280"));
        }
        if (index.column() == LightStateColumn) {
            return row.online && row.lightOn ? QColor(QStringLiteral("#b45309")) : QColor(QStringLiteral("#6b7280"));
        }
    }

    if (role == Qt::FontRole) {
        if (index.column() == NameColumn || index.column() == StatusColumn) {
            QFont font;
            font.setBold(true);
            return font;
        }
        if (index.column() == TemperatureColumn && row.tempLevel != 0) {
            QFont font;
            font.setBold(true);
            return font;
        }
    }

    if (role == Qt::ToolTipRole) {
        if (index.column() == StatusColumn) {
            return row.online ? QStringLiteral("设备在线，最近已收到遥测/心跳") : QStringLiteral("设备离线");
        }
        if ((index.column() == TemperatureColumn && row.tempLevel != 0)
            || (index.column() == HumidityColumn && row.humLevel != 0)
            || (index.column() == LightColumn && row.lightLevel != 0)) {
            return QStringLiteral("数值超出当前配置的阈值范围，红色为超上限，蓝色为低于下限");
        }
    }

    return QVariant();
}

QVariant DeviceTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::TextAlignmentRole) {
        return QVariant(Qt::AlignCenter);
    }
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case NameColumn:
        return QStringLiteral("房间节点");
    case StatusColumn:
        return QStringLiteral("状态");
    case TemperatureColumn:
        return QStringLiteral("温度(℃)");
    case HumidityColumn:
        return QStringLiteral("湿度(%)");
    case LightColumn:
        return QStringLiteral("光照(lx)");
    case FanColumn:
        return QStringLiteral("风扇");
    case LightStateColumn:
        return QStringLiteral("灯光");
    default:
        return QVariant();
    }
}
