#include "connectionpage.h"
#include "ui/conntimelinewidget.h"
#include "models/connectioneventmodel.h"
#include "protocol.h"

#include <QDateTime>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableView>
#include <QVBoxLayout>

ConnectionPage::ConnectionPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(10);

    // ---------------- 上方：时间线 ----------------
    auto *timelineGroup = new QGroupBox(QStringLiteral("连接状态时间线（最近 3 分钟滚动 · 断线重连可视化）"), this);
    auto *timelineLayout = new QVBoxLayout(timelineGroup);
    timelineLayout->setContentsMargins(10, 16, 10, 8);

    m_timeline = new ConnectionTimelineWidget(timelineGroup);
    timelineLayout->addWidget(m_timeline);

    auto *timelineHint = new QLabel(
        QStringLiteral("绿色条表示设备在线，红色条表示连接后的离线间隙，灰色条表示尚未成功连接；竖线与圆点标记每次状态迁移（红色为离线/超时/断线，绿色为上线/恢复），条带随时间向右延伸。"),
        timelineGroup);
    timelineHint->setObjectName(QStringLiteral("hintLabel"));
    timelineHint->setWordWrap(true);
    timelineLayout->addWidget(timelineHint);
    rootLayout->addWidget(timelineGroup, 0);

    QVector<QPair<QString, QString>> rooms;
    const auto devices = Protocol::defaultDevices();
    for (const auto &device : devices) {
        rooms.append(qMakePair(device.id, device.name));
    }
    m_timeline->setRooms(rooms);
    const qint64 startMs = QDateTime::currentMSecsSinceEpoch();
    for (const auto &device : devices) {
        m_timeline->addPoint(device.id, startMs, false);
    }

    // ---------------- 下方：事件表 ----------------
    auto *eventGroup = new QGroupBox(QStringLiteral("连接事件记录"), this);
    auto *eventLayout = new QVBoxLayout(eventGroup);
    eventLayout->setContentsMargins(10, 14, 10, 10);
    eventLayout->setSpacing(6);

    m_model = new ConnectionEventModel(this);
    m_table = new QTableView(eventGroup);
    m_table->setObjectName(QStringLiteral("connectionEventTable"));
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(30);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(ConnectionEventModel::TimeColumn, 90);
    m_table->setColumnWidth(ConnectionEventModel::DeviceColumn, 100);
    m_table->setColumnWidth(ConnectionEventModel::EventColumn, 115);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->setMinimumHeight(190);
    eventLayout->addWidget(m_table, 1);

    auto *footerLayout = new QHBoxLayout;
    m_countLabel = new QLabel(QStringLiteral("共 0 条连接事件"), eventGroup);
    auto *eventHint = new QLabel(
        QStringLiteral("记录设备的 hello 上线、恢复在线、主动离线、心跳超时、连接断开、重复连接等状态变化，配合时间线可回看断线与恢复全过程。"),
        eventGroup);
    eventHint->setObjectName(QStringLiteral("hintLabel"));
    eventHint->setWordWrap(true);
    footerLayout->addWidget(m_countLabel);
    footerLayout->addSpacing(16);
    footerLayout->addWidget(eventHint, 1);
    eventLayout->addLayout(footerLayout);
    rootLayout->addWidget(eventGroup, 1);
}

void ConnectionPage::recordStatusChange(const QString &deviceId, bool online, const QString &eventType,
                                        const QString &detail, qint64 timestampMs)
{
    m_timeline->addPoint(deviceId, timestampMs, online);

    ConnectionEventRow row;
    row.timeText = QDateTime::fromMSecsSinceEpoch(timestampMs).toString(QStringLiteral("HH:mm:ss"));
    row.deviceName = Protocol::deviceName(deviceId);
    row.eventType = eventType;
    row.detail = detail;
    m_model->appendRow(row);
    m_countLabel->setText(QStringLiteral("共 %1 条连接事件").arg(m_model->rowCount()));
    m_table->scrollToBottom();
}

int ConnectionPage::eventCount() const
{
    return m_model->rowCount();
}
