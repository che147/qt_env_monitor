#ifndef COMPAREPAGE_H
#define COMPAREPAGE_H

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>

class CompareStatsModel;
class QComboBox;
class QLabel;
class QLineSeries;
class QChart;
class QChartView;
class QDateTimeAxis;
class QTableView;
class QValueAxis;

// 拓展页：多房间对比。将客厅/卧室/书房的同一指标叠加在同一张 Qt Charts 曲线上，
// 并在下方表格给出最近 60 个采样点的当前值、最值、平均值统计。
class ComparePage : public QWidget
{
    Q_OBJECT
public:
    explicit ComparePage(QWidget *parent = nullptr);

    void addSample(const QString &deviceId, qint64 timestampMs, double temperature,
                   double humidity, double light);
    int sampleCount(const QString &deviceId) const;

private slots:
    void onMetricChanged(int index);

private:
    enum Metric { Temperature = 0, Humidity = 1, Light = 2 };
    struct Sample {
        qint64 timestampMs = 0;
        double temperature = 0.0;
        double humidity = 0.0;
        double light = 0.0;
    };
    struct RoomTrack {
        QString id;
        QString name;
        QColor color;
        QVector<Sample> samples;
    };

    Metric currentMetric() const;
    QString metricTitle() const;
    QString metricUnit() const;
    int metricDecimals() const;
    double metricValue(const Sample &sample, Metric metric) const;
    void rebuildChart();
    void updateStats();

    QComboBox *m_metricCombo = nullptr;
    QLabel *m_hintLabel = nullptr;
    QChart *m_chart = nullptr;
    QChartView *m_view = nullptr;
    QDateTimeAxis *m_axisX = nullptr;
    QValueAxis *m_axisY = nullptr;
    QLineSeries *m_series[3] = {nullptr, nullptr, nullptr};
    CompareStatsModel *m_statsModel = nullptr;
    QTableView *m_statsTable = nullptr;
    QVector<RoomTrack> m_rooms;
};

#endif // COMPAREPAGE_H
