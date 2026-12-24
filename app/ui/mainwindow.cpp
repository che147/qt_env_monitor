#include "mainwindow.h"
#include "ui/comparepage.h"
#include "ui/connectionpage.h"
#include "ui/historypage.h"
#include "ui/logpage.h"
#include "ui/monitorpage.h"
#include "ui/thresholdpage.h"
#include "core/databaseworker.h"
#include "core/thresholdservice.h"
#include "net/tcpserver.h"
#include "protocol.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QMetaObject>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(TcpServer *server, ThresholdService *thresholds, DatabaseWorker *worker,
                       const QString &userName, bool admin, QWidget *parent)
    : QMainWindow(parent)
    , m_server(server)
    , m_thresholds(thresholds)
    , m_worker(worker)
    , m_userName(userName)
    , m_admin(admin)
{
    setWindowTitle(QStringLiteral("室内环境监测与智能调节系统 - %1 %2")
                       .arg(admin ? QStringLiteral("管理员") : QStringLiteral("访客"), userName));
    resize(1360, 880);
    setMinimumSize(1160, 760);

    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralWidget"));
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *header = new QWidget(central);
    header->setObjectName(QStringLiteral("headerBar"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(18, 10, 18, 10);
    headerLayout->setSpacing(12);

    auto *titleLayout = new QVBoxLayout;
    titleLayout->setSpacing(1);
    auto *titleLabel = new QLabel(QStringLiteral("室内环境监测与智能调节系统"), header);
    titleLabel->setObjectName(QStringLiteral("appTitle"));
    auto *subtitleLabel = new QLabel(
        QStringLiteral("2026 秋季《Qt 应用程序开发》课程设计 · 题库第 2 题 · 2023415100130 翁丞贤"), header);
    subtitleLabel->setObjectName(QStringLiteral("appSubtitle"));
    titleLayout->addWidget(titleLabel);
    titleLayout->addWidget(subtitleLabel);
    headerLayout->addLayout(titleLayout);
    headerLayout->addStretch();

    auto *userChip = new QLabel(
        QStringLiteral("当前用户：%1（%2）")
            .arg(admin ? QStringLiteral("管理员") : QStringLiteral("访客"), userName),
        header);
    userChip->setObjectName(QStringLiteral("userChip"));
    headerLayout->addWidget(userChip, 0, Qt::AlignVCenter);
    rootLayout->addWidget(header);

    m_monitorPage = new MonitorPage(thresholds, this);
    m_comparePage = new ComparePage(this);
    m_historyPage = new HistoryPage(this);
    m_thresholdPage = new ThresholdPage(thresholds, this);
    m_connectionPage = new ConnectionPage(this);
    m_logPage = new LogPage(this);

    m_tabs = new QTabWidget(central);
    m_tabs->setObjectName(QStringLiteral("mainTabs"));
    m_tabs->addTab(m_monitorPage, QStringLiteral("实时监控"));
    m_tabs->addTab(m_comparePage, QStringLiteral("多房间对比"));
    m_tabs->addTab(m_historyPage, QStringLiteral("历史查询"));
    m_tabs->addTab(m_thresholdPage, QStringLiteral("阈值配置"));
    m_tabs->addTab(m_connectionPage, QStringLiteral("连接状态"));
    m_tabs->addTab(m_logPage, QStringLiteral("通信日志"));
    rootLayout->addWidget(m_tabs, 1);

    // 切到历史查询页时自动按当前时间范围刷新，避免必须手动点“查询”才能看到新入库数据
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
        if (m_tabs->widget(index) == m_historyPage) {
            m_historyPage->refresh();
        }
    });

    setCentralWidget(central);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(m_statusLabel, 1);

    m_monitorPage->setAdmin(m_admin);
    m_thresholdPage->setAdmin(m_admin);
    m_autoMode = m_monitorPage->autoModeEnabled();

    connect(m_monitorPage, &MonitorPage::controlRequested, this, &MainWindow::onControlRequested);
    connect(m_monitorPage, &MonitorPage::autoModeChanged, this, &MainWindow::onAutoModeChanged);
    connect(m_monitorPage, &MonitorPage::currentDeviceChanged, this, &MainWindow::onCurrentDeviceChanged);

    connect(m_server, &TcpServer::telemetryReceived, this, &MainWindow::onTelemetry);
    connect(m_server, &TcpServer::deviceUpdated, this, &MainWindow::onDeviceUpdated);
    connect(m_server, &TcpServer::deviceOnlineChanged, this, &MainWindow::onDeviceOnlineChanged);
    connect(m_server, &TcpServer::logEntry, this, &MainWindow::onServerLog);
    connect(m_server, &TcpServer::commandFinished, this, &MainWindow::onCommandFinished);
    connect(m_server, &TcpServer::serverError, this, &MainWindow::onServerError);
    connect(m_worker, &DatabaseWorker::storageError, this, &MainWindow::onStorageError);

    // 遥测数据从通信线程/主线程跨线程排队写入后台数据库线程
    connect(m_server, &TcpServer::telemetryReceived, m_worker, &DatabaseWorker::insertTelemetry,
            Qt::QueuedConnection);

    connect(m_thresholds, &ThresholdService::thresholdsChanged, this, [this]() { refreshDevices(); });

    refreshDevices();
}

QString MainWindow::userName() const
{
    return m_userName;
}

bool MainWindow::isAdmin() const
{
    return m_admin;
}

bool MainWindow::realtimeAutoMode() const
{
    return m_autoMode;
}

QVector<DeviceRow> MainWindow::buildRows() const
{
    QVector<DeviceRow> rows;
    const QVector<DeviceState> devices = m_server->devices();
    for (const DeviceState &state : devices) {
        DeviceRow row;
        row.id = state.id;
        row.name = state.name;
        row.online = state.online;
        row.hasTelemetry = state.hasTelemetry;
        row.temperature = state.temperature;
        row.humidity = state.humidity;
        row.light = state.light;
        row.fanOn = state.fanOn;
        row.lightOn = state.lightOn;
        if (state.online && state.hasTelemetry) {
            row.tempLevel = m_thresholds->evaluate(state.id, QStringLiteral("temperature"), state.temperature);
            row.humLevel = m_thresholds->evaluate(state.id, QStringLiteral("humidity"), state.humidity);
            row.lightLevel = m_thresholds->evaluate(state.id, QStringLiteral("light"), state.light);
        }
        rows.append(row);
    }
    return rows;
}

void MainWindow::refreshDevices()
{
    m_monitorPage->setDevices(buildRows());
    updateStatusBar();
}

void MainWindow::updateStatusBar()
{
    int onlineCount = 0;
    const QVector<DeviceState> devices = m_server->devices();
    for (const DeviceState &state : devices) {
        if (state.online) {
            ++onlineCount;
        }
    }
    const QString currentNode = m_currentDeviceId.isEmpty()
                                    ? QStringLiteral("--")
                                    : Protocol::deviceName(m_currentDeviceId);
    m_statusLabel->setText(
        QStringLiteral("服务监听 127.0.0.1:%1 ｜ 在线设备 %2/%3 ｜ 自动调节：%4 ｜ 当前节点：%5 ｜ 当前用户：%6（%7）")
            .arg(m_server->serverPort())
            .arg(onlineCount)
            .arg(devices.size())
            .arg(m_autoMode ? QStringLiteral("开启") : QStringLiteral("关闭"))
            .arg(currentNode)
            .arg(m_userName, m_admin ? QStringLiteral("管理员") : QStringLiteral("访客")));
}

QString MainWindow::formatSensorValue(const QString &sensor, double value) const
{
    if (sensor == QLatin1String("light")) {
        return QStringLiteral("%1 lx").arg(value, 0, 'f', 0);
    }
    if (sensor == QLatin1String("humidity")) {
        return QStringLiteral("%1 %").arg(value, 0, 'f', 1);
    }
    return QStringLiteral("%1 ℃").arg(value, 0, 'f', 1);
}

void MainWindow::addSystemLog(const QString &type, const QString &device, const QString &summary)
{
    LogRow row;
    row.time = Protocol::formatLogTime(QDateTime::currentMSecsSinceEpoch());
    row.direction = QStringLiteral("系统");
    row.device = device;
    row.type = type;
    row.summary = summary;
    m_logPage->appendLog(row);
}

void MainWindow::onTelemetry(const QString &deviceId, double temperature, double humidity,
                             double light, qint64 timestampMs)
{
    m_monitorPage->addSample(deviceId, timestampMs, temperature, humidity, light);
    m_comparePage->addSample(deviceId, timestampMs, temperature, humidity, light);
    evaluateAlarms(deviceId, temperature, humidity, light);
    if (m_autoMode) {
        runAutoControl(deviceId, temperature, humidity, light);
    }
}

void MainWindow::evaluateAlarms(const QString &deviceId, double temperature, double humidity,
                                double light)
{
    struct Item {
        const char *sensor;
        double value;
    };
    const Item items[] = {
        {"temperature", temperature},
        {"humidity", humidity},
        {"light", light},
    };
    const QString device = Protocol::deviceName(deviceId);

    for (const Item &item : items) {
        const QString sensor = QString::fromLatin1(item.sensor);
        const int level = m_thresholds->evaluate(deviceId, sensor, item.value);
        const QString key = deviceId + QLatin1Char('|') + sensor;
        const int previous = m_alarmLevels.value(key, 0);
        if (level == previous) {
            continue;
        }
        m_alarmLevels.insert(key, level);

        ThresholdRange range;
        const bool hasRange = m_thresholds->range(deviceId, sensor, &range);
        const QString sensorName = ThresholdService::sensorDisplayName(sensor);
        const QString valueText = formatSensorValue(sensor, item.value);

        if (level == 0) {
            if (hasRange) {
                addSystemLog(QStringLiteral("恢复"), device,
                             QStringLiteral("%1 %2 %3 已恢复到阈值范围（%4 ~ %5）")
                                 .arg(device, sensorName, valueText,
                                      formatSensorValue(sensor, range.low),
                                      formatSensorValue(sensor, range.high)));
            }
            continue;
        }

        const QString limitText = hasRange ? formatSensorValue(sensor, level > 0 ? range.high : range.low)
                                           : QStringLiteral("--");
        addSystemLog(QStringLiteral("告警"), device,
                     QStringLiteral("%1 %2 %3 %4 %5")
                         .arg(device, sensorName, valueText,
                              level > 0 ? QStringLiteral("超过上限") : QStringLiteral("低于下限"),
                              limitText));
    }
}

void MainWindow::runAutoControl(const QString &deviceId, double temperature, double humidity,
                                double light)
{
    Q_UNUSED(humidity)

    DeviceState state;
    bool found = false;
    const QVector<DeviceState> devices = m_server->devices();
    for (const DeviceState &item : devices) {
        if (item.id == deviceId) {
            state = item;
            found = true;
            break;
        }
    }
    if (!found || !state.online) {
        return;
    }

    ThresholdRange range;
    // 温度联动：超过上限自动开风扇，回落 2℃ 后自动关闭（仅关闭自动开启的风扇）
    if (m_thresholds->range(deviceId, QStringLiteral("temperature"), &range)) {
        if (temperature > range.high && !state.fanOn
            && !m_server->hasPendingCommand(deviceId, QString::fromLatin1(Protocol::Command::SetFan))) {
            QJsonObject params;
            params.insert(QStringLiteral("on"), true);
            if (m_server->sendControl(deviceId, QString::fromLatin1(Protocol::Command::SetFan), params)) {
                m_autoFanOn.insert(deviceId);
                addSystemLog(QStringLiteral("自动调节"), state.name,
                             QStringLiteral("%1 温度 %2 超过上限 %3，自动下发开启风扇命令")
                                 .arg(state.name, formatSensorValue(QStringLiteral("temperature"), temperature),
                                      formatSensorValue(QStringLiteral("temperature"), range.high)));
            }
        } else if (state.fanOn && m_autoFanOn.contains(deviceId) && temperature < range.high - 2.0
                   && !m_server->hasPendingCommand(deviceId, QString::fromLatin1(Protocol::Command::SetFan))) {
            QJsonObject params;
            params.insert(QStringLiteral("on"), false);
            if (m_server->sendControl(deviceId, QString::fromLatin1(Protocol::Command::SetFan), params)) {
                m_autoFanOn.remove(deviceId);
                addSystemLog(QStringLiteral("自动调节"), state.name,
                             QStringLiteral("%1 温度回落至 %2（低于上限 2℃），自动下发关闭风扇命令")
                                 .arg(state.name, formatSensorValue(QStringLiteral("temperature"), temperature)));
            }
        }
    }

    // 光照联动：低于下限自动开灯，回升 100lx 后自动关闭（仅关闭自动开启的灯光）
    if (m_thresholds->range(deviceId, QStringLiteral("light"), &range)) {
        if (light < range.low && !state.lightOn
            && !m_server->hasPendingCommand(deviceId, QString::fromLatin1(Protocol::Command::SetLight))) {
            QJsonObject params;
            params.insert(QStringLiteral("on"), true);
            if (m_server->sendControl(deviceId, QString::fromLatin1(Protocol::Command::SetLight), params)) {
                m_autoLightOn.insert(deviceId);
                addSystemLog(QStringLiteral("自动调节"), state.name,
                             QStringLiteral("%1 光照 %2 低于下限 %3，自动下发开启灯光命令")
                                 .arg(state.name, formatSensorValue(QStringLiteral("light"), light),
                                      formatSensorValue(QStringLiteral("light"), range.low)));
            }
        } else if (state.lightOn && m_autoLightOn.contains(deviceId) && light > range.low + 100.0
                   && !m_server->hasPendingCommand(deviceId, QString::fromLatin1(Protocol::Command::SetLight))) {
            QJsonObject params;
            params.insert(QStringLiteral("on"), false);
            if (m_server->sendControl(deviceId, QString::fromLatin1(Protocol::Command::SetLight), params)) {
                m_autoLightOn.remove(deviceId);
                addSystemLog(QStringLiteral("自动调节"), state.name,
                             QStringLiteral("%1 光照回升至 %2（高于下限 100lx），自动下发关闭灯光命令")
                                 .arg(state.name, formatSensorValue(QStringLiteral("light"), light)));
            }
        }
    }
}

void MainWindow::onDeviceUpdated(const QString &deviceId)
{
    Q_UNUSED(deviceId)
    refreshDevices();
}

void MainWindow::onDeviceOnlineChanged(const QString &deviceId, bool online, const QString &reason)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QString eventType;
    if (online) {
        if (!m_everOnline.contains(deviceId)) {
            eventType = QStringLiteral("上线");
            m_everOnline.insert(deviceId);
        } else {
            eventType = QStringLiteral("恢复在线");
        }
    } else {
        eventType = QStringLiteral("离线");
    }
    m_connectionPage->recordStatusChange(deviceId, online, eventType, reason, now);
    refreshDevices();
}

void MainWindow::onServerLog(const QString &time, const QString &direction, const QString &device,
                             const QString &type, const QString &summary, const QString &raw)
{
    LogRow row;
    row.time = time;
    row.direction = direction;
    row.device = device;
    row.type = type;
    row.summary = summary;
    row.raw = raw;
    m_logPage->appendLog(row);
}

void MainWindow::onCommandFinished(qint64 seq, const QString &deviceId, const QString &command,
                                   const QString &paramsJson, const QString &status,
                                   const QString &detail, qint64 timestampMs)
{
    m_monitorPage->showCommandResult(status == QLatin1String("ok"), command, seq, detail);

    if (m_worker) {
        QMetaObject::invokeMethod(
            m_worker, "insertCommandLog", Qt::QueuedConnection,
            Q_ARG(QString, deviceId), Q_ARG(QString, command), Q_ARG(QString, paramsJson),
            Q_ARG(qint64, seq), Q_ARG(QString, status), Q_ARG(QString, detail),
            Q_ARG(qint64, timestampMs));
    }
    refreshDevices();
}

void MainWindow::onStorageError(const QString &message)
{
    addSystemLog(QStringLiteral("存储错误"), QStringLiteral("数据库"), message);
}

void MainWindow::onServerError(const QString &message)
{
    addSystemLog(QStringLiteral("服务错误"), QStringLiteral("服务端"), message);
}

void MainWindow::onControlRequested(const QString &deviceId, const QString &command, bool on)
{
    if (!m_admin) {
        return;
    }
    // 手动操作后不再由自动调节接管该执行器，避免刚开启就被自动逻辑关闭
    if (command == QLatin1String(Protocol::Command::SetFan)) {
        m_autoFanOn.remove(deviceId);
    } else if (command == QLatin1String(Protocol::Command::SetLight)) {
        m_autoLightOn.remove(deviceId);
    }
    QJsonObject params;
    params.insert(QStringLiteral("on"), on);
    m_server->sendControl(deviceId, command, params);
}

void MainWindow::onAutoModeChanged(bool enabled)
{
    m_autoMode = enabled;
    addSystemLog(QStringLiteral("系统"), QStringLiteral("系统"),
                 enabled ? QStringLiteral("自动调节已开启") : QStringLiteral("自动调节已关闭"));
    if (enabled) {
        const QVector<DeviceState> devices = m_server->devices();
        for (const DeviceState &state : devices) {
            if (state.online && state.hasTelemetry) {
                runAutoControl(state.id, state.temperature, state.humidity, state.light);
            }
        }
    }
    updateStatusBar();
}

void MainWindow::onCurrentDeviceChanged(const QString &deviceId)
{
    m_currentDeviceId = deviceId;
    updateStatusBar();
}
