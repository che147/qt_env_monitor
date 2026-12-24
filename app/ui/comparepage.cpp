#include "comparepage.h"
#include "models/comparestatsmodel.h"
#include "protocol.h"

#include <QChart>
#include <QChartView>
#include <QComboBox>
#include <QDateTime>
#include <QDateTimeAxis>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineSeries>
#include <QPainter>
#include <QTableView>
#include <QValueAxis>
#include <QVBoxLayout>
#include <cmath>

ComparePage::ComparePage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(10);

    // ---------------- 顶部：指标选择 ----------------
    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(10);
    auto *metricLabel = new QLabel(QStringLiteral("对比指标"), this);
    m_metricCombo = new QComboBox(this);
    m_metricCombo->addItem(QStringLiteral("温度（℃）"));
    m_metricCombo->addItem(QStringLiteral("湿度（%）"));
    m_metricCombo->addItem(QStringLiteral("光照（lx）"));
    m_metricCombo->setMinimumWidth(160);
    m_hintLabel = new QLabel(this);
    m_hintLabel->setObjectName(QStringLiteral("hintLabel"));
    m_hintLabel->setWordWrap(false);
    toolbar->addWidget(metricLabel);
    toolbar->addWidget(m_metricCombo);
    toolbar->addSpacing(8);
    toolbar->addWidget(m_hintLabel, 1);
    rootLayout->addLayout(toolbar);

    // ---------------- 中部：三房间对比曲线 ----------------
    auto *chartGroup = new QGroupBox(QStringLiteral("多房间趋势对比（同一指标叠加）"), this);
    auto *chartLayout = new QVBoxLayout(chartGroup);
    chartLayout->setContentsMargins(8, 14, 8, 8);

    m_chart = new QChart;
    m_chart->legend()->setVisible(true);
    m_chart->legend()->setAlignment(Qt::AlignBottom);
    m_chart->setMargins(QMargins(4, 4, 4, 4));
    m_chart->setBackgroundRoundness(0);
    m_chart->setAnimationOptions(QChart::NoAnimation);

    const auto devices = Protocol::defaultDevices();
    const QColor colors[] = {QColor(QStringLiteral("#2563eb")), QColor(QStringLiteral("#dc2626")),
                             QColor(QStringLiteral("#16a34a"))};
    for (int i = 0; i < devices.size() && i < 3; ++i) {
        RoomTrack track;
        track.id = devices.at(i).id;
        track.name = devices.at(i).name;
        track.color = colors[i];
        m_rooms.append(track);

        m_series[i] = new QLineSeries;
        m_series[i]->setName(track.name);
        QPen pen(track.color);
        pen.setWidth(2);
        m_series[i]->setPen(pen);
        m_chart->addSeries(m_series[i]);
    }

    m_axisX = new QDateTimeAxis;
    m_axisX->setFormat(QStringLiteral("hh:mm:ss"));
    m_axisX->setTickCount(5);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);

    m_axisY = new QValueAxis;
    m_axisY->setRange(0, 50);
    m_axisY->setTickCount(6);
    m_axisY->setLabelFormat(QStringLiteral("%.0f"));
    m_chart->addAxis(m_axisY, Qt::AlignLeft);

    for (int i = 0; i < m_rooms.size(); ++i) {
        m_series[i]->attachAxis(m_axisX);
        m_series[i]->attachAxis(m_axisY);
    }

    m_view = new QChartView(m_chart, chartGroup);
    m_view->setRenderHint(QPainter::Antialiasing);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setMinimumHeight(280);
    chartLayout->addWidget(m_view);
    rootLayout->addWidget(chartGroup, 1);

    // ---------------- 底部：统计表 ----------------
    auto *statsGroup = new QGroupBox(QStringLiteral("对比统计（当前指标 · 最近 60 个采样点）"), this);
    auto *statsLayout = new QVBoxLayout(statsGroup);
    statsLayout->setContentsMargins(10, 14, 10, 10);

    m_statsModel = new CompareStatsModel(this);
    m_statsTable = new QTableView(statsGroup);
    m_statsTable->setModel(m_statsModel);
    m_statsTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_statsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_statsTable->setAlternatingRowColors(true);
    m_statsTable->setShowGrid(false);
    m_statsTable->verticalHeader()->setVisible(false);
    m_statsTable->verticalHeader()->setDefaultSectionSize(34);
    m_statsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_statsTable->horizontalHeader()->setHighlightSections(false);
    m_statsTable->setFixedHeight(170);
    m_statsTable->setFocusPolicy(Qt::NoFocus);
    statsLayout->addWidget(m_statsTable);
    rootLayout->addWidget(statsGroup, 0);

    connect(m_metricCombo, &QComboBox::currentIndexChanged, this, &ComparePage::onMetricChanged);

    onMetricChanged(0);
}

ComparePage::Metric ComparePage::currentMetric() const
{
    return static_cast<Metric>(m_metricCombo->currentIndex());
}

QString ComparePage::metricTitle() const
{
    switch (currentMetric()) {
    case Temperature:
        return QStringLiteral("多房间温度对比");
    case Humidity:
        return QStringLiteral("多房间湿度对比");
    case Light:
        return QStringLiteral("多房间光照对比");
    }
    return QStringLiteral("多房间对比");
}

QString ComparePage::metricUnit() const
{
    switch (currentMetric()) {
    case Temperature:
        return QStringLiteral("℃");
    case Humidity:
        return QStringLiteral("%");
    case Light:
        return QStringLiteral("lx");
    }
    return QString();
}

int ComparePage::metricDecimals() const
{
    return currentMetric() == Light ? 0 : 1;
}

double ComparePage::metricValue(const Sample &sample, Metric metric) const
{
    switch (metric) {
    case Temperature:
        return sample.temperature;
    case Humidity:
        return sample.humidity;
    case Light:
        return sample.light;
    }
    return 0.0;
}

int ComparePage::sampleCount(const QString &deviceId) const
{
    for (const RoomTrack &room : m_rooms) {
        if (room.id == deviceId) {
            return room.samples.size();
        }
    }
    return 0;
}

void ComparePage::addSample(const QString &deviceId, qint64 timestampMs, double temperature,
                            double humidity, double light)
{
    for (RoomTrack &room : m_rooms) {
        if (room.id != deviceId) {
            continue;
        }
        Sample sample;
        sample.timestampMs = timestampMs;
        sample.temperature = temperature;
        sample.humidity = humidity;
        sample.light = light;
        room.samples.append(sample);
        while (room.samples.size() > 60) {
            room.samples.removeFirst();
        }
        break;
    }
    rebuildChart();
    updateStats();
}

void ComparePage::rebuildChart()
{
    const Metric metric = currentMetric();
    m_chart->setTitle(QStringLiteral("%1（最近 2 分钟，最多 60 个采样点）").arg(metricTitle()));

    qint64 latestTs = 0;
    bool hasData = false;
    double maxValue = 0.0;
    for (int i = 0; i < m_rooms.size(); ++i) {
        const RoomTrack &room = m_rooms.at(i);
        m_series[i]->clear();
        for (const Sample &sample : room.samples) {
            m_series[i]->append(static_cast<qreal>(sample.timestampMs), metricValue(sample, metric));
            latestTs = qMax(latestTs, sample.timestampMs);
            maxValue = qMax(maxValue, metricValue(sample, metric));
            hasData = true;
        }
    }

    if (!hasData) {
        latestTs = QDateTime::currentMSecsSinceEpoch();
    }
    m_axisX->setRange(QDateTime::fromMSecsSinceEpoch(latestTs - 120000),
                      QDateTime::fromMSecsSinceEpoch(latestTs));

    switch (metric) {
    case Temperature: {
        m_axisY->setTitleText(QStringLiteral("温度 ℃"));
        double top = 50.0;
        if (hasData) {
            top = qMax(top, std::ceil(maxValue * 1.1 / 10.0) * 10.0);
        }
        m_axisY->setRange(0, top);
        break;
    }
    case Humidity:
        m_axisY->setTitleText(QStringLiteral("湿度 %"));
        m_axisY->setRange(0, 100);
        break;
    case Light: {
        m_axisY->setTitleText(QStringLiteral("光照 lx"));
        double top = 1200.0;
        if (hasData) {
            top = qMax(top, std::ceil(maxValue * 1.1 / 100.0) * 100.0);
        }
        m_axisY->setRange(0, top);
        break;
    }
    }
}

void ComparePage::updateStats()
{
    const Metric metric = currentMetric();
    const int decimals = metricDecimals();
    const QString unit = metricUnit();
    m_hintLabel->setText(QStringLiteral("三房间同图叠加，切换指标即时重绘；统计窗口为最近 60 个采样点（约 2 分钟）。"));

    QVector<CompareStatRow> rows;
    for (const RoomTrack &room : m_rooms) {
        CompareStatRow row;
        row.roomId = room.id;
        row.roomName = room.name;
        row.color = room.color;
        row.sampleCount = room.samples.size();
        if (!room.samples.isEmpty()) {
            double minimum = metricValue(room.samples.first(), metric);
            double maximum = minimum;
            double sum = 0.0;
            for (const Sample &sample : room.samples) {
                const double value = metricValue(sample, metric);
                minimum = qMin(minimum, value);
                maximum = qMax(maximum, value);
                sum += value;
            }
            const double average = sum / room.samples.size();
            const double current = metricValue(room.samples.last(), metric);
            auto format = [decimals, &unit](double value) {
                return QStringLiteral("%1 %2").arg(value, 0, 'f', decimals).arg(unit);
            };
            row.current = format(current);
            row.minimum = format(minimum);
            row.maximum = format(maximum);
            row.average = format(average);
        }
        rows.append(row);
    }
    m_statsModel->setRows(rows);
}

void ComparePage::onMetricChanged(int index)
{
    Q_UNUSED(index)
    rebuildChart();
    updateStats();
}
