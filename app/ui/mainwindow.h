#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "models/devicetablemodel.h"

#include <QHash>
#include <QMainWindow>
#include <QSet>

class ComparePage;
class ConnectionPage;
class DatabaseWorker;
class HistoryPage;
class QLabel;
class LogPage;
class MonitorPage;
class QTabWidget;
class TcpServer;
class ThresholdPage;
class ThresholdService;
class QCloseEvent;

// 主窗口：装配四个功能页签，连接通信服务端、阈值服务、写库线程与界面交互，
// 并负责告警状态迁移日志与自动调节策略（温度联动风扇、光照联动灯光）。
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(TcpServer *server, ThresholdService *thresholds, DatabaseWorker *worker,
               const QString &userName, bool admin, QWidget *parent = nullptr);

    QString userName() const;
    bool isAdmin() const;
    bool realtimeAutoMode() const;

private slots:
    void onTelemetry(const QString &deviceId, double temperature, double humidity, double light,
                     qint64 timestampMs);
    void onDeviceUpdated(const QString &deviceId);
    void onDeviceOnlineChanged(const QString &deviceId, bool online, const QString &reason);
    void onServerLog(const QString &time, const QString &direction, const QString &device,
                     const QString &type, const QString &summary, const QString &raw);
    void onCommandFinished(qint64 seq, const QString &deviceId, const QString &command,
                           const QString &paramsJson, const QString &status, const QString &detail,
                           qint64 timestampMs);
    void onStorageError(const QString &message);
    void onServerError(const QString &message);
    void onControlRequested(const QString &deviceId, const QString &command, bool on);
    void onAutoModeChanged(bool enabled);
    void onCurrentDeviceChanged(const QString &deviceId);

private:
    QVector<DeviceRow> buildRows() const;
    void refreshDevices();
    void addSystemLog(const QString &type, const QString &device, const QString &summary);
    void updateStatusBar();
    void runAutoControl(const QString &deviceId, double temperature, double humidity, double light);
    void evaluateAlarms(const QString &deviceId, double temperature, double humidity, double light);
    QString formatSensorValue(const QString &sensor, double value) const;

    TcpServer *m_server = nullptr;
    ThresholdService *m_thresholds = nullptr;
    DatabaseWorker *m_worker = nullptr;
    QString m_userName;
    bool m_admin = false;
    bool m_autoMode = true;
    QString m_currentDeviceId;

    QTabWidget *m_tabs = nullptr;
    MonitorPage *m_monitorPage = nullptr;
    ComparePage *m_comparePage = nullptr;
    HistoryPage *m_historyPage = nullptr;
    ThresholdPage *m_thresholdPage = nullptr;
    ConnectionPage *m_connectionPage = nullptr;
    LogPage *m_logPage = nullptr;
    QLabel *m_statusLabel = nullptr;

    QHash<QString, int> m_alarmLevels; // key: deviceId|sensor，记录上一次告警级别用于日志迁移
    QSet<QString> m_autoFanOn;        // 由自动调节开启风扇的节点
    QSet<QString> m_autoLightOn;      // 由自动调节开启灯光的节点
    QSet<QString> m_everOnline;       // 记录曾经上线过的节点，用于区分“上线”与“恢复在线”
};

#endif // MAINWINDOW_H
