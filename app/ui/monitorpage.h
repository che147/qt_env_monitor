#ifndef MONITORPAGE_H
#define MONITORPAGE_H

#include "models/devicetablemodel.h"

#include <QHash>
#include <QWidget>

class QCheckBox;
class QDateTimeAxis;
class QLabel;
class QLineSeries;
class QPushButton;
class QChart;
class QChartView;
class QTableView;
class QValueAxis;
class ThresholdService;

// 实时监控页：左侧设备列表（Model/View），右侧选中节点实时值与执行器控制，
// 下方两张 Qt Charts 曲线（温湿度趋势、光照趋势），保存每节点最近 60 个采样点。
class MonitorPage : public QWidget
{
    Q_OBJECT
public:
    explicit MonitorPage(const ThresholdService *thresholds, QWidget *parent = nullptr);

    void setAdmin(bool admin);
    void setAutoMode(bool enabled);
    void setDevices(const QVector<DeviceRow> &rows);
    void addSample(const QString &deviceId, qint64 timestampMs, double temperature,
                   double humidity, double light);
    void showCommandResult(bool ok, const QString &command, qint64 seq, const QString &detail);

    QString currentDeviceId() const;
    bool autoModeEnabled() const;
    int sampleCount(const QString &deviceId) const;

signals:
    void controlRequested(const QString &deviceId, const QString &command, bool on);
    void autoModeChanged(bool enabled);
    void currentDeviceChanged(const QString &deviceId);

private slots:
    void onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous);
    void onFanButtonClicked();
    void onLightButtonClicked();
    void onAutoToggled(bool checked);

private:
    struct Sample {
        qint64 timestampMs = 0;
        double temperature = 0.0;
        double humidity = 0.0;
        double light = 0.0;
    };

    void buildCharts();
    void refreshCurrentDetail();
    void rebuildSeriesForCurrent();
    void refreshAxisRanges();
    void applySelection(int row);
    const DeviceRow *findRow(const QString &deviceId) const;
    void setValueLabel(QLabel *label, const QString &text, int level);
    void updateThresholdHint(QLabel *hint, const QString &deviceId, const QString &sensor,
                             double value, int level, bool hasData);
    void updateControlButtons(const DeviceRow &row);

    const ThresholdService *m_thresholds = nullptr;

    QTableView *m_table = nullptr;
    DeviceTableModel *m_model = nullptr;

    QLabel *m_roomTitle = nullptr;
    QLabel *m_onlineBadge = nullptr;
    QLabel *m_tempValue = nullptr;
    QLabel *m_humValue = nullptr;
    QLabel *m_lightValue = nullptr;
    QLabel *m_tempHint = nullptr;
    QLabel *m_humHint = nullptr;
    QLabel *m_lightHint = nullptr;
    QLabel *m_fanState = nullptr;
    QLabel *m_lightState = nullptr;
    QPushButton *m_fanButton = nullptr;
    QPushButton *m_lightButton = nullptr;
    QCheckBox *m_autoCheck = nullptr;
    QLabel *m_feedbackLabel = nullptr;

    QChart *m_envChart = nullptr;
    QChart *m_lightChart = nullptr;
    QChartView *m_envView = nullptr;
    QChartView *m_lightView = nullptr;
    QLineSeries *m_tempSeries = nullptr;
    QLineSeries *m_humSeries = nullptr;
    QLineSeries *m_lightSeries = nullptr;
    QDateTimeAxis *m_envAxisX = nullptr;
    QDateTimeAxis *m_lightAxisX = nullptr;
    QValueAxis *m_tempAxisY = nullptr;
    QValueAxis *m_humAxisY = nullptr;
    QValueAxis *m_lightAxisY = nullptr;

    QHash<QString, QVector<Sample>> m_samples;
    QString m_currentDeviceId;
    bool m_admin = false;
    bool m_syncingSelection = false;
    bool m_updatingControls = false;
};

#endif // MONITORPAGE_H
