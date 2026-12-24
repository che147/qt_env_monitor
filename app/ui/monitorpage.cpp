#include "monitorpage.h"
#include "protocol.h"
#include "core/thresholdservice.h"

#include <QCheckBox>
#include <QChart>
#include <QChartView>
#include <QDateTime>
#include <QDateTimeAxis>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineSeries>
#include <QPainter>
#include <QPushButton>
#include <QTableView>
#include <QValueAxis>
#include <QVBoxLayout>
#include <cmath>

QString MonitorPage::currentDeviceId() const
{
    return m_currentDeviceId;
}

bool MonitorPage::autoModeEnabled() const
{
    return m_autoCheck && m_autoCheck->isChecked();
}

int MonitorPage::sampleCount(const QString &deviceId) const
{
    return m_samples.value(deviceId).size();
}

MonitorPage::MonitorPage(const ThresholdService *thresholds, QWidget *parent)
    : QWidget(parent)
    , m_thresholds(thresholds)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(10);

    // ---------------- 上部：左侧设备列表 + 右侧选中节点详情 ----------------
    auto *topLayout = new QHBoxLayout;
    topLayout->setSpacing(10);

    auto *deviceGroup = new QGroupBox(QStringLiteral("房间节点总览"), this);
    auto *deviceLayout = new QVBoxLayout(deviceGroup);
    deviceLayout->setContentsMargins(10, 14, 10, 10);
    deviceLayout->setSpacing(6);

    m_model = new DeviceTableModel(this);
    m_table = new QTableView(deviceGroup);
    m_table->setObjectName(QStringLiteral("deviceTable"));
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(40);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setMinimumSectionSize(52);
    m_table->setMinimumHeight(170);
    deviceLayout->addWidget(m_table);
    auto *tableTip = new QLabel(QStringLiteral("选中一行查看该节点实时值、控制与趋势曲线；数值越限时红色为超上限、蓝色为低于下限。"), deviceGroup);
    tableTip->setObjectName(QStringLiteral("hintLabel"));
    tableTip->setWordWrap(true);
    deviceLayout->addWidget(tableTip);

    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            &MonitorPage::onCurrentRowChanged);

    // 右侧详情与控制
    auto *detailGroup = new QGroupBox(QStringLiteral("选中节点 · 实时状态与控制"), this);
    auto *detailLayout = new QVBoxLayout(detailGroup);
    detailLayout->setContentsMargins(14, 14, 14, 12);
    detailLayout->setSpacing(10);

    auto *titleRow = new QHBoxLayout;
    m_roomTitle = new QLabel(QStringLiteral("未选择节点"), detailGroup);
    m_roomTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_onlineBadge = new QLabel(QStringLiteral("● 离线"), detailGroup);
    m_onlineBadge->setObjectName(QStringLiteral("statusBadge"));
    titleRow->addWidget(m_roomTitle);
    titleRow->addStretch();
    titleRow->addWidget(m_onlineBadge);
    detailLayout->addLayout(titleRow);

    auto makeCard = [this](const QString &title, QLabel **valueOut, QLabel **hintOut) -> QFrame * {
        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("valueCard"));
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(14, 10, 14, 10);
        layout->setSpacing(2);
        auto *titleLabel = new QLabel(title, card);
        titleLabel->setObjectName(QStringLiteral("cardTitle"));
        auto *valueLabel = new QLabel(QStringLiteral("--"), card);
        valueLabel->setObjectName(QStringLiteral("cardValue"));
        auto *hintLabel = new QLabel(QStringLiteral("等待遥测数据"), card);
        hintLabel->setObjectName(QStringLiteral("cardHint"));
        hintLabel->setWordWrap(true);
        layout->addWidget(titleLabel);
        layout->addWidget(valueLabel);
        layout->addWidget(hintLabel);
        if (valueOut) {
            *valueOut = valueLabel;
        }
        if (hintOut) {
            *hintOut = hintLabel;
        }
        return card;
    };

    auto *cardsRow = new QHBoxLayout;
    cardsRow->setSpacing(10);
    cardsRow->addWidget(makeCard(QStringLiteral("温度"), &m_tempValue, &m_tempHint));
    cardsRow->addWidget(makeCard(QStringLiteral("湿度"), &m_humValue, &m_humHint));
    cardsRow->addWidget(makeCard(QStringLiteral("光照"), &m_lightValue, &m_lightHint));
    detailLayout->addLayout(cardsRow);

    auto *controlRow = new QHBoxLayout;
    controlRow->setSpacing(8);
    m_fanState = new QLabel(QStringLiteral("风扇：--"), detailGroup);
    m_fanState->setObjectName(QStringLiteral("actuatorState"));
    m_fanButton = new QPushButton(QStringLiteral("开启风扇"), detailGroup);
    m_lightState = new QLabel(QStringLiteral("灯光：--"), detailGroup);
    m_lightState->setObjectName(QStringLiteral("actuatorState"));
    m_lightButton = new QPushButton(QStringLiteral("开启灯光"), detailGroup);
    m_fanButton->setMinimumWidth(100);
    m_lightButton->setMinimumWidth(100);
    controlRow->addWidget(m_fanState);
    controlRow->addWidget(m_fanButton);
    controlRow->addSpacing(16);
    controlRow->addWidget(m_lightState);
    controlRow->addWidget(m_lightButton);
    controlRow->addStretch();
    detailLayout->addLayout(controlRow);

    m_autoCheck = new QCheckBox(
        QStringLiteral("自动调节：温度超过上限自动开风扇（回落 2℃ 后关闭）；光照低于下限自动开灯（回升 100lx 后关闭）"),
        detailGroup);
    m_autoCheck->setChecked(true);
    m_autoCheck->setEnabled(false);
    detailLayout->addWidget(m_autoCheck);

    m_feedbackLabel = new QLabel(QStringLiteral("操作反馈将显示在这里"), detailGroup);
    m_feedbackLabel->setObjectName(QStringLiteral("feedbackLabel"));
    m_feedbackLabel->setWordWrap(true);
    detailLayout->addWidget(m_feedbackLabel);
    detailLayout->addStretch();

    topLayout->addWidget(deviceGroup, 5);
    topLayout->addWidget(detailGroup, 6);
    rootLayout->addLayout(topLayout, 0);

    // ---------------- 下部：两张 Qt Charts 曲线 ----------------
    buildCharts();

    auto *chartGroup = new QGroupBox(QStringLiteral("趋势曲线（当前节点，最近 2 分钟 / 最多 60 个采样点）"), this);
    auto *chartLayout = new QHBoxLayout(chartGroup);
    chartLayout->setContentsMargins(8, 12, 8, 8);
    chartLayout->setSpacing(8);
    chartLayout->addWidget(m_envView, 1);
    chartLayout->addWidget(m_lightView, 1);
    rootLayout->addWidget(chartGroup, 1);

    connect(m_fanButton, &QPushButton::clicked, this, &MonitorPage::onFanButtonClicked);
    connect(m_lightButton, &QPushButton::clicked, this, &MonitorPage::onLightButtonClicked);
    connect(m_autoCheck, &QCheckBox::toggled, this, &MonitorPage::onAutoToggled);
}

void MonitorPage::buildCharts()
{
    m_envChart = new QChart;
    m_envChart->setTitle(QStringLiteral("温湿度趋势"));
    m_envChart->legend()->setVisible(true);
    m_envChart->legend()->setAlignment(Qt::AlignBottom);
    m_envChart->setMargins(QMargins(4, 4, 4, 4));
    m_envChart->setBackgroundRoundness(0);
    m_envChart->setAnimationOptions(QChart::NoAnimation);

    m_tempSeries = new QLineSeries;
    m_tempSeries->setName(QStringLiteral("温度(℃)"));
    QPen tempPen(QColor(QStringLiteral("#dc2626")));
    tempPen.setWidth(2);
    m_tempSeries->setPen(tempPen);

    m_humSeries = new QLineSeries;
    m_humSeries->setName(QStringLiteral("湿度(%)"));
    QPen humPen(QColor(QStringLiteral("#2563eb")));
    humPen.setWidth(2);
    m_humSeries->setPen(humPen);

    m_envChart->addSeries(m_tempSeries);
    m_envChart->addSeries(m_humSeries);

    m_envAxisX = new QDateTimeAxis;
    m_envAxisX->setFormat(QStringLiteral("hh:mm:ss"));
    m_envAxisX->setTickCount(4);
    m_envAxisX->setLabelsAngle(0);
    m_envChart->addAxis(m_envAxisX, Qt::AlignBottom);

    m_tempAxisY = new QValueAxis;
    m_tempAxisY->setRange(0, 50);
    m_tempAxisY->setTickCount(6);
    m_tempAxisY->setLabelFormat(QStringLiteral("%.0f"));
    m_tempAxisY->setTitleText(QStringLiteral("温度 ℃"));
    m_envChart->addAxis(m_tempAxisY, Qt::AlignLeft);

    m_humAxisY = new QValueAxis;
    m_humAxisY->setRange(0, 100);
    m_humAxisY->setTickCount(6);
    m_humAxisY->setLabelFormat(QStringLiteral("%.0f"));
    m_humAxisY->setTitleText(QStringLiteral("湿度 %"));
    m_envChart->addAxis(m_humAxisY, Qt::AlignRight);

    m_tempSeries->attachAxis(m_envAxisX);
    m_tempSeries->attachAxis(m_tempAxisY);
    m_humSeries->attachAxis(m_envAxisX);
    m_humSeries->attachAxis(m_humAxisY);

    m_envView = new QChartView(m_envChart, this);
    m_envView->setRenderHint(QPainter::Antialiasing);
    m_envView->setFrameShape(QFrame::NoFrame);
    m_envView->setMinimumHeight(230);

    m_lightChart = new QChart;
    m_lightChart->setTitle(QStringLiteral("光照趋势"));
    m_lightChart->legend()->setVisible(true);
    m_lightChart->legend()->setAlignment(Qt::AlignBottom);
    m_lightChart->setMargins(QMargins(4, 4, 4, 4));
    m_lightChart->setBackgroundRoundness(0);
    m_lightChart->setAnimationOptions(QChart::NoAnimation);

    m_lightSeries = new QLineSeries;
    m_lightSeries->setName(QStringLiteral("光照(lx)"));
    QPen lightPen(QColor(QStringLiteral("#d97706")));
    lightPen.setWidth(2);
    m_lightSeries->setPen(lightPen);
    m_lightChart->addSeries(m_lightSeries);

    m_lightAxisX = new QDateTimeAxis;
    m_lightAxisX->setFormat(QStringLiteral("hh:mm:ss"));
    m_lightAxisX->setTickCount(4);
    m_lightChart->addAxis(m_lightAxisX, Qt::AlignBottom);

    m_lightAxisY = new QValueAxis;
    m_lightAxisY->setRange(0, 1200);
    m_lightAxisY->setTickCount(7);
    m_lightAxisY->setLabelFormat(QStringLiteral("%.0f"));
    m_lightAxisY->setTitleText(QStringLiteral("光照 lx"));
    m_lightChart->addAxis(m_lightAxisY, Qt::AlignLeft);

    m_lightSeries->attachAxis(m_lightAxisX);
    m_lightSeries->attachAxis(m_lightAxisY);

    m_lightView = new QChartView(m_lightChart, this);
    m_lightView->setRenderHint(QPainter::Antialiasing);
    m_lightView->setFrameShape(QFrame::NoFrame);
    m_lightView->setMinimumHeight(230);

    refreshAxisRanges();
}

void MonitorPage::setAdmin(bool admin)
{
    m_admin = admin;
    m_autoCheck->setEnabled(admin);
    if (const DeviceRow *row = findRow(m_currentDeviceId)) {
        updateControlButtons(*row);
    } else {
        m_fanButton->setEnabled(false);
        m_lightButton->setEnabled(false);
    }
}

void MonitorPage::setAutoMode(bool enabled)
{
    m_updatingControls = true;
    m_autoCheck->setChecked(enabled);
    m_updatingControls = false;
}

void MonitorPage::setDevices(const QVector<DeviceRow> &rows)
{
    const QString keepDeviceId = m_currentDeviceId;
    m_model->setRows(rows);

    int row = m_model->rowOfDevice(keepDeviceId);
    if (row < 0) {
        row = rows.isEmpty() ? -1 : 0;
    }
    const QString newDeviceId = row >= 0 ? m_model->deviceIdAt(row) : QString();

    if (row >= 0) {
        m_syncingSelection = true;
        m_table->selectRow(row);
        m_syncingSelection = false;
    }

    if (newDeviceId != m_currentDeviceId) {
        m_currentDeviceId = newDeviceId;
        rebuildSeriesForCurrent();
        emit currentDeviceChanged(m_currentDeviceId);
    }
    refreshCurrentDetail();
}

const DeviceRow *MonitorPage::findRow(const QString &deviceId) const
{
    static DeviceRow cache;
    const QVector<DeviceRow> rows = m_model->rows();
    for (const DeviceRow &row : rows) {
        if (row.id == deviceId) {
            cache = row;
            return &cache;
        }
    }
    return nullptr;
}

void MonitorPage::onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED(previous)
    if (m_syncingSelection) {
        return;
    }
    if (!current.isValid()) {
        return;
    }
    applySelection(current.row());
}

void MonitorPage::applySelection(int row)
{
    const QString id = m_model->deviceIdAt(row);
    if (id.isEmpty()) {
        return;
    }
    if (id == m_currentDeviceId) {
        refreshCurrentDetail();
        return;
    }
    m_currentDeviceId = id;
    rebuildSeriesForCurrent();
    refreshCurrentDetail();
    emit currentDeviceChanged(id);
}

void MonitorPage::setValueLabel(QLabel *label, const QString &text, int level)
{
    QColor color(QStringLiteral("#111827"));
    if (level > 0) {
        color = QColor(QStringLiteral("#dc2626"));
    } else if (level < 0) {
        color = QColor(QStringLiteral("#2563eb"));
    }
    label->setText(text);
    label->setStyleSheet(QStringLiteral("font-size:26px; font-weight:700; color:%1;").arg(color.name()));
}

void MonitorPage::updateThresholdHint(QLabel *hint, const QString &deviceId, const QString &sensor,
                                      double value, int level, bool hasData)
{
    Q_UNUSED(value)
    if (!hasData) {
        hint->setText(QStringLiteral("等待遥测数据"));
        hint->setStyleSheet(QStringLiteral("color:#9ca3af;"));
        return;
    }
    const bool isLight = (sensor == QLatin1String("light"));
    const QString unit = ThresholdService::sensorUnit(sensor);
    const int decimals = isLight ? 0 : 1;
    ThresholdRange range;
    QString rangeText = QStringLiteral("未配置阈值");
    if (m_thresholds && m_thresholds->range(deviceId, sensor, &range)) {
        rangeText = QStringLiteral("阈值 %1~%2 %3")
                        .arg(range.low, 0, 'f', decimals)
                        .arg(range.high, 0, 'f', decimals)
                        .arg(unit);
    }
    if (level > 0) {
        hint->setText(QStringLiteral("超上限 · %1").arg(rangeText));
        hint->setStyleSheet(QStringLiteral("color:#dc2626; font-weight:600;"));
    } else if (level < 0) {
        hint->setText(QStringLiteral("低于下限 · %1").arg(rangeText));
        hint->setStyleSheet(QStringLiteral("color:#2563eb; font-weight:600;"));
    } else {
        hint->setText(QStringLiteral("正常 · %1").arg(rangeText));
        hint->setStyleSheet(QStringLiteral("color:#6b7280;"));
    }
}

void MonitorPage::updateControlButtons(const DeviceRow &row)
{
    const bool canControl = m_admin && row.online;
    m_fanButton->setEnabled(canControl);
    m_lightButton->setEnabled(canControl);
    m_fanButton->setText(row.fanOn ? QStringLiteral("关闭风扇") : QStringLiteral("开启风扇"));
    m_lightButton->setText(row.lightOn ? QStringLiteral("关闭灯光") : QStringLiteral("开启灯光"));

    const QString fanText = row.online ? (row.fanOn ? QStringLiteral("运行中") : QStringLiteral("关闭"))
                                       : QStringLiteral("离线");
    const QString lightText = row.online ? (row.lightOn ? QStringLiteral("开启") : QStringLiteral("关闭"))
                                         : QStringLiteral("离线");
    m_fanState->setText(QStringLiteral("风扇：%1").arg(fanText));
    m_fanState->setStyleSheet(row.online && row.fanOn
                                  ? QStringLiteral("color:#0f766e; font-weight:600;")
                                  : QStringLiteral("color:#6b7280;"));
    m_lightState->setText(QStringLiteral("灯光：%1").arg(lightText));
    m_lightState->setStyleSheet(row.online && row.lightOn
                                    ? QStringLiteral("color:#b45309; font-weight:600;")
                                    : QStringLiteral("color:#6b7280;"));
}

void MonitorPage::refreshCurrentDetail()
{
    const DeviceRow *row = findRow(m_currentDeviceId);
    if (!row) {
        m_roomTitle->setText(QStringLiteral("未选择节点"));
        m_onlineBadge->setText(QStringLiteral("● 离线"));
        m_onlineBadge->setStyleSheet(QStringLiteral("color:#6b7280;"));
        setValueLabel(m_tempValue, QStringLiteral("--"), 0);
        setValueLabel(m_humValue, QStringLiteral("--"), 0);
        setValueLabel(m_lightValue, QStringLiteral("--"), 0);
        m_fanButton->setEnabled(false);
        m_lightButton->setEnabled(false);
        return;
    }

    m_roomTitle->setText(QStringLiteral("%1节点").arg(row->name));
    if (!row->online) {
        m_onlineBadge->setText(QStringLiteral("● 离线"));
        m_onlineBadge->setStyleSheet(QStringLiteral("color:#6b7280;"));
    } else if (!row->hasTelemetry) {
        m_onlineBadge->setText(QStringLiteral("● 在线 · 等待首帧"));
        m_onlineBadge->setStyleSheet(QStringLiteral("color:#16a34a;"));
    } else {
        m_onlineBadge->setText(QStringLiteral("● 在线"));
        m_onlineBadge->setStyleSheet(QStringLiteral("color:#16a34a;"));
    }

    const bool hasData = row->online && row->hasTelemetry;
    if (hasData) {
        setValueLabel(m_tempValue, QStringLiteral("%1 ℃").arg(row->temperature, 0, 'f', 1), row->tempLevel);
        setValueLabel(m_humValue, QStringLiteral("%1 %").arg(row->humidity, 0, 'f', 1), row->humLevel);
        setValueLabel(m_lightValue, QStringLiteral("%1 lx").arg(row->light, 0, 'f', 0), row->lightLevel);
    } else {
        setValueLabel(m_tempValue, QStringLiteral("--"), 0);
        setValueLabel(m_humValue, QStringLiteral("--"), 0);
        setValueLabel(m_lightValue, QStringLiteral("--"), 0);
    }
    updateThresholdHint(m_tempHint, row->id, QStringLiteral("temperature"), row->temperature, row->tempLevel, hasData);
    updateThresholdHint(m_humHint, row->id, QStringLiteral("humidity"), row->humidity, row->humLevel, hasData);
    updateThresholdHint(m_lightHint, row->id, QStringLiteral("light"), row->light, row->lightLevel, hasData);

    updateControlButtons(*row);
}

void MonitorPage::addSample(const QString &deviceId, qint64 timestampMs, double temperature,
                            double humidity, double light)
{
    Sample sample;
    sample.timestampMs = timestampMs;
    sample.temperature = temperature;
    sample.humidity = humidity;
    sample.light = light;

    auto &list = m_samples[deviceId];
    list.append(sample);
    while (list.size() > 60) {
        list.removeFirst();
    }

    if (deviceId != m_currentDeviceId) {
        return;
    }

    m_tempSeries->append(static_cast<qreal>(timestampMs), temperature);
    m_humSeries->append(static_cast<qreal>(timestampMs), humidity);
    m_lightSeries->append(static_cast<qreal>(timestampMs), light);
    for (QLineSeries *series : {m_tempSeries, m_humSeries, m_lightSeries}) {
        const int count = series->count();
        if (count > 60) {
            series->removePoints(0, count - 60);
        }
    }
    refreshAxisRanges();
}

void MonitorPage::rebuildSeriesForCurrent()
{
    if (!m_tempSeries) {
        return;
    }
    m_tempSeries->clear();
    m_humSeries->clear();
    m_lightSeries->clear();
    const auto list = m_samples.value(m_currentDeviceId);
    for (const Sample &sample : list) {
        m_tempSeries->append(static_cast<qreal>(sample.timestampMs), sample.temperature);
        m_humSeries->append(static_cast<qreal>(sample.timestampMs), sample.humidity);
        m_lightSeries->append(static_cast<qreal>(sample.timestampMs), sample.light);
    }
    refreshAxisRanges();
}

void MonitorPage::refreshAxisRanges()
{
    if (!m_envAxisX) {
        return;
    }
    const auto list = m_samples.value(m_currentDeviceId);
    qint64 endMs = QDateTime::currentMSecsSinceEpoch();
    if (!list.isEmpty()) {
        endMs = list.last().timestampMs;
    }
    const qint64 startMs = endMs - 120000;
    const QDateTime startTime = QDateTime::fromMSecsSinceEpoch(startMs);
    const QDateTime endTime = QDateTime::fromMSecsSinceEpoch(endMs);
    m_envAxisX->setRange(startTime, endTime);
    m_lightAxisX->setRange(startTime, endTime);

    double maxTemp = 50.0;
    double maxLight = 1200.0;
    for (const Sample &sample : list) {
        maxTemp = qMax(maxTemp, sample.temperature * 1.1);
        maxLight = qMax(maxLight, sample.light * 1.1);
    }
    const double tempCeil = std::ceil(maxTemp / 10.0) * 10.0;
    const double lightCeil = std::ceil(maxLight / 100.0) * 100.0;
    if (m_tempAxisY->max() != tempCeil) {
        m_tempAxisY->setRange(0, tempCeil);
    }
    if (m_lightAxisY->max() != lightCeil) {
        m_lightAxisY->setRange(0, lightCeil);
    }
}

void MonitorPage::onFanButtonClicked()
{
    const DeviceRow *row = findRow(m_currentDeviceId);
    if (!row || !m_admin) {
        return;
    }
    const bool target = !row->fanOn;
    m_feedbackLabel->setText(QStringLiteral("已下发：%1风扇，等待设备应答…")
                                 .arg(target ? QStringLiteral("开启") : QStringLiteral("关闭")));
    m_feedbackLabel->setStyleSheet(QStringLiteral("color:#6b7280;"));
    emit controlRequested(row->id, QString::fromLatin1(Protocol::Command::SetFan), target);
}

void MonitorPage::onLightButtonClicked()
{
    const DeviceRow *row = findRow(m_currentDeviceId);
    if (!row || !m_admin) {
        return;
    }
    const bool target = !row->lightOn;
    m_feedbackLabel->setText(QStringLiteral("已下发：%1灯光，等待设备应答…")
                                 .arg(target ? QStringLiteral("开启") : QStringLiteral("关闭")));
    m_feedbackLabel->setStyleSheet(QStringLiteral("color:#6b7280;"));
    emit controlRequested(row->id, QString::fromLatin1(Protocol::Command::SetLight), target);
}

void MonitorPage::onAutoToggled(bool checked)
{
    if (m_updatingControls) {
        return;
    }
    emit autoModeChanged(checked);
}

void MonitorPage::showCommandResult(bool ok, const QString &command, qint64 seq, const QString &detail)
{
    QString displayName = command;
    if (command == QLatin1String(Protocol::Command::SetFan)) {
        displayName = QStringLiteral("风扇");
    } else if (command == QLatin1String(Protocol::Command::SetLight)) {
        displayName = QStringLiteral("灯光");
    }
    const QString seqText = seq > 0 ? QStringLiteral("（seq=%1）").arg(seq) : QString();
    if (ok) {
        m_feedbackLabel->setText(QStringLiteral("%1命令执行成功%2：%3").arg(displayName, seqText, detail));
        m_feedbackLabel->setStyleSheet(QStringLiteral("color:#15803d; font-weight:600;"));
    } else {
        m_feedbackLabel->setText(QStringLiteral("%1命令失败%2：%3").arg(displayName, seqText, detail));
        m_feedbackLabel->setStyleSheet(QStringLiteral("color:#dc2626; font-weight:600;"));
    }
}
