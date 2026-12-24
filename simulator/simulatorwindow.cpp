#include "simulatorwindow.h"
#include "protocol.h"

#include <QAbstractSocket>
#include <QCheckBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollBar>
#include <QSpinBox>
#include <QTcpSocket>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

SimulatorWindow::SimulatorWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("设备模拟器 - 室内环境节点（三房间）"));
    resize(880, 720);
    setMinimumSize(800, 640);

    m_timer = new QTimer(this);
    m_timer->setInterval(2000);
    connect(m_timer, &QTimer::timeout, this, &SimulatorWindow::onTick);

    buildUi();
    updateConnectionStatus();
}

void SimulatorWindow::startAutoConnect()
{
    onConnectClicked();
}

QWidget *SimulatorWindow::buildRoomGroup(Room &room)
{
    auto *group = new QGroupBox(QStringLiteral("%1节点（%2）").arg(room.name, room.id), this);
    auto *layout = new QVBoxLayout(group);
    layout->setContentsMargins(12, 14, 12, 10);
    layout->setSpacing(8);

    room.online = new QCheckBox(QStringLiteral("在线（参与上报并响应命令）"), group);
    room.online->setChecked(true);
    const QString deviceId = room.id;
    connect(room.online, &QCheckBox::toggled, this,
            [this, deviceId](bool checked) { onRoomOnlineToggled(deviceId, checked); });
    layout->addWidget(room.online);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(8);
    form->setVerticalSpacing(7);

    room.temperature = new QDoubleSpinBox(group);
    room.temperature->setRange(-10.0, 60.0);
    room.temperature->setDecimals(1);
    room.temperature->setSingleStep(0.5);
    room.temperature->setSuffix(QStringLiteral(" ℃"));

    room.humidity = new QDoubleSpinBox(group);
    room.humidity->setRange(0.0, 100.0);
    room.humidity->setDecimals(1);
    room.humidity->setSingleStep(1.0);
    room.humidity->setSuffix(QStringLiteral(" %"));

    room.light = new QSpinBox(group);
    room.light->setRange(0, 5000);
    room.light->setSingleStep(10);
    room.light->setSuffix(QStringLiteral(" lx"));

    room.fanState = new QLabel(group);
    room.lightState = new QLabel(group);
    applyRoomLabels(room);

    form->addRow(QStringLiteral("温度基准"), room.temperature);
    form->addRow(QStringLiteral("湿度基准"), room.humidity);
    form->addRow(QStringLiteral("光照基准"), room.light);
    form->addRow(QStringLiteral("风扇状态"), room.fanState);
    form->addRow(QStringLiteral("灯光状态"), room.lightState);
    layout->addLayout(form);

    auto *tip = new QLabel(QStringLiteral("调高“温度基准”可触发超温告警与自动风扇；取消“在线”可测试离线与命令超时。"), group);
    tip->setObjectName(QStringLiteral("hintLabel"));
    tip->setWordWrap(true);
    layout->addWidget(tip);
    return group;
}

void SimulatorWindow::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(10);

    // ---------------- 连接设置 ----------------
    auto *connectGroup = new QGroupBox(QStringLiteral("连接设置（三个房间节点各自建立独立 TCP 连接）"), this);
    auto *connectLayout = new QHBoxLayout(connectGroup);
    connectLayout->setContentsMargins(14, 14, 14, 12);
    connectLayout->setSpacing(8);

    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), connectGroup);
    m_hostEdit->setFixedWidth(130);
    m_portSpin = new QSpinBox(connectGroup);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(Protocol::DefaultPort);
    m_portSpin->setFixedWidth(90);
    m_connectButton = new QPushButton(QStringLiteral("连接"), connectGroup);
    m_connectButton->setObjectName(QStringLiteral("primaryButton"));
    m_disconnectButton = new QPushButton(QStringLiteral("断开"), connectGroup);
    m_statusLabel = new QLabel(QStringLiteral("● 未连接"), connectGroup);
    m_statusLabel->setObjectName(QStringLiteral("connStatus"));

    connectLayout->addWidget(new QLabel(QStringLiteral("服务器地址"), connectGroup));
    connectLayout->addWidget(m_hostEdit);
    connectLayout->addWidget(new QLabel(QStringLiteral("端口"), connectGroup));
    connectLayout->addWidget(m_portSpin);
    connectLayout->addSpacing(6);
    connectLayout->addWidget(m_connectButton);
    connectLayout->addWidget(m_disconnectButton);
    connectLayout->addSpacing(10);
    connectLayout->addWidget(m_statusLabel);
    connectLayout->addStretch();
    rootLayout->addWidget(connectGroup);

    // ---------------- 模拟参数 ----------------
    auto *paramGroup = new QGroupBox(QStringLiteral("模拟参数"), this);
    auto *paramOuter = new QVBoxLayout(paramGroup);
    paramOuter->setContentsMargins(14, 14, 14, 12);
    paramOuter->setSpacing(8);
    auto *paramLayout = new QHBoxLayout;
    paramLayout->setSpacing(12);

    m_intervalSpin = new QSpinBox(paramGroup);
    m_intervalSpin->setRange(500, 10000);
    m_intervalSpin->setSingleStep(500);
    m_intervalSpin->setValue(2000);
    m_intervalSpin->setSuffix(QStringLiteral(" ms"));

    m_jitterCheck = new QCheckBox(QStringLiteral("自动波动（±0.4℃/±1.5%/±15lx）"), paramGroup);
    m_jitterCheck->setChecked(true);
    m_ackCheck = new QCheckBox(QStringLiteral("自动应答控制命令"), paramGroup);
    m_ackCheck->setChecked(true);
    m_pauseCheck = new QCheckBox(QStringLiteral("暂停上报（模拟心跳丢失）"), paramGroup);

    paramLayout->addWidget(new QLabel(QStringLiteral("上报间隔"), paramGroup));
    paramLayout->addWidget(m_intervalSpin);
    paramLayout->addWidget(m_jitterCheck);
    paramLayout->addWidget(m_ackCheck);
    paramLayout->addWidget(m_pauseCheck);
    paramLayout->addStretch();
    paramOuter->addLayout(paramLayout);

    auto *quickLayout = new QHBoxLayout;
    quickLayout->setSpacing(8);
    m_overheatButton = new QPushButton(QStringLiteral("客厅超温 33℃"), paramGroup);
    m_overheatButton->setToolTip(QStringLiteral("一键把客厅温度基准调到 33℃（触发超温告警并自动开启风扇）"));
    m_restoreButton = new QPushButton(QStringLiteral("客厅恢复 26℃"), paramGroup);
    m_restoreButton->setToolTip(QStringLiteral("一键把客厅温度基准恢复到 26℃（触发自动关闭风扇）"));
    quickLayout->addWidget(new QLabel(QStringLiteral("快捷演示"), paramGroup));
    quickLayout->addWidget(m_overheatButton);
    quickLayout->addWidget(m_restoreButton);
    quickLayout->addSpacing(8);
    auto *quickHint = new QLabel(QStringLiteral("一键修改客厅温度基准，观察超温告警与风扇自动联动"), paramGroup);
    quickHint->setObjectName(QStringLiteral("hintLabel"));
    quickLayout->addWidget(quickHint);
    quickLayout->addStretch();
    paramOuter->addLayout(quickLayout);
    rootLayout->addWidget(paramGroup);

    // ---------------- 三房间节点 ----------------
    m_rooms.clear();
    const auto devices = Protocol::defaultDevices();
    struct Defaults {
        double temperature;
        double humidity;
        int light;
    };
    const Defaults defaults[] = {
        {26.0, 55.0, 320},
        {24.5, 52.0, 200},
        {25.0, 50.0, 420},
    };
    for (int i = 0; i < devices.size(); ++i) {
        Room room;
        room.id = devices.at(i).id;
        room.name = devices.at(i).name;
        m_rooms.append(room);
    }

    auto *roomsLayout = new QHBoxLayout;
    roomsLayout->setSpacing(10);
    for (int i = 0; i < m_rooms.size(); ++i) {
        Room &room = m_rooms[i];
        QWidget *group = buildRoomGroup(room);
        room.temperature->setValue(defaults[i].temperature);
        room.humidity->setValue(defaults[i].humidity);
        room.light->setValue(defaults[i].light);
        roomsLayout->addWidget(group, 1);
    }
    rootLayout->addLayout(roomsLayout);

    // 连接建立后再创建 socket 并绑定信号（每个房间节点一条 TCP 连接）
    for (Room &room : m_rooms) {
        room.socket = new QTcpSocket(this);
        const QString deviceId = room.id;
        connect(room.socket, &QTcpSocket::connected, this, [this, deviceId]() {
            if (Room *target = findRoom(deviceId)) {
                onRoomConnected(target);
            }
        });
        connect(room.socket, &QTcpSocket::disconnected, this, [this, deviceId]() {
            if (Room *target = findRoom(deviceId)) {
                onRoomDisconnected(target);
            }
        });
        connect(room.socket, &QAbstractSocket::errorOccurred, this,
                [this, deviceId](QAbstractSocket::SocketError) {
                    if (Room *target = findRoom(deviceId)) {
                        onRoomError(target);
                    }
                });
        connect(room.socket, &QTcpSocket::readyRead, this, [this, deviceId]() {
            if (Room *target = findRoom(deviceId)) {
                onRoomReadyRead(target);
            }
        });
    }

    // ---------------- 模拟器日志 ----------------
    auto *logGroup = new QGroupBox(QStringLiteral("模拟器运行日志"), this);
    auto *logLayout = new QVBoxLayout(logGroup);
    logLayout->setContentsMargins(12, 14, 12, 10);
    m_logView = new QPlainTextEdit(logGroup);
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(400);
    m_logView->setMinimumHeight(130);
    m_logView->setObjectName(QStringLiteral("simLog"));
    logLayout->addWidget(m_logView);
    rootLayout->addWidget(logGroup, 1);

    connect(m_connectButton, &QPushButton::clicked, this, &SimulatorWindow::onConnectClicked);
    connect(m_disconnectButton, &QPushButton::clicked, this, &SimulatorWindow::onDisconnectClicked);
    connect(m_intervalSpin, &QSpinBox::valueChanged, this, [this](int value) { m_timer->setInterval(value); });
    connect(m_overheatButton, &QPushButton::clicked, this, [this]() {
        if (Room *living = findRoom(QStringLiteral("living"))) {
            living->temperature->setValue(33.0);
            appendLog(QStringLiteral("快捷演示：客厅温度基准设为 33.0℃（高于上限 30℃，可触发超温告警与自动风扇）"));
        }
    });
    connect(m_restoreButton, &QPushButton::clicked, this, [this]() {
        if (Room *living = findRoom(QStringLiteral("living"))) {
            living->temperature->setValue(26.0);
            appendLog(QStringLiteral("快捷演示：客厅温度基准恢复为 26.0℃（回落后可触发自动关闭风扇）"));
        }
    });
    connect(m_pauseCheck, &QCheckBox::toggled, this, [this](bool checked) {
        appendLog(checked ? QStringLiteral("已暂停上报：停止发送遥测与心跳，用于模拟设备失联（约 6 秒后主程序判定离线）")
                          : QStringLiteral("已恢复上报"));
    });

    appendLog(QStringLiteral("模拟器已启动：请先启动主程序，再点击“连接”"));
}

SimulatorWindow::Room *SimulatorWindow::findRoom(const QString &deviceId)
{
    for (Room &room : m_rooms) {
        if (room.id == deviceId) {
            return &room;
        }
    }
    return nullptr;
}

void SimulatorWindow::applyRoomLabels(Room &room)
{
    room.fanState->setText(room.fanOn ? QStringLiteral("开启（运行中）") : QStringLiteral("关闭"));
    room.fanState->setStyleSheet(room.fanOn ? QStringLiteral("color:#0f766e; font-weight:600;")
                                            : QStringLiteral("color:#6b7280;"));
    room.lightState->setText(room.lightOn ? QStringLiteral("开启") : QStringLiteral("关闭"));
    room.lightState->setStyleSheet(room.lightOn ? QStringLiteral("color:#b45309; font-weight:600;")
                                                : QStringLiteral("color:#6b7280;"));
}

void SimulatorWindow::updateConnectionStatus()
{
    int connected = 0;
    int active = 0;
    for (const Room &room : m_rooms) {
        const QAbstractSocket::SocketState state = room.socket ? room.socket->state()
                                                               : QAbstractSocket::UnconnectedState;
        if (state == QAbstractSocket::ConnectedState) {
            ++connected;
        }
        if (state != QAbstractSocket::UnconnectedState) {
            ++active;
        }
    }
    const int total = m_rooms.size();
    const bool anyActive = active > 0;
    m_connectButton->setEnabled(!anyActive);
    m_disconnectButton->setEnabled(anyActive);
    m_hostEdit->setEnabled(!anyActive);
    m_portSpin->setEnabled(!anyActive);

    if (connected == total && total > 0) {
        m_statusLabel->setText(QStringLiteral("● 已连接 %1/%2 · %3:%4")
                                   .arg(connected)
                                   .arg(total)
                                   .arg(m_hostEdit->text().trimmed())
                                   .arg(m_portSpin->value()));
        m_statusLabel->setStyleSheet(QStringLiteral("color:#16a34a; font-weight:600;"));
    } else if (connected > 0) {
        m_statusLabel->setText(QStringLiteral("● 部分连接 %1/%2").arg(connected).arg(total));
        m_statusLabel->setStyleSheet(QStringLiteral("color:#b45309; font-weight:600;"));
    } else if (anyActive) {
        m_statusLabel->setText(QStringLiteral("● 连接中…"));
        m_statusLabel->setStyleSheet(QStringLiteral("color:#b45309; font-weight:600;"));
    } else {
        m_statusLabel->setText(QStringLiteral("● 未连接"));
        m_statusLabel->setStyleSheet(QStringLiteral("color:#6b7280; font-weight:600;"));
        if (m_timer && m_timer->isActive()) {
            m_timer->stop();
        }
    }
}

void SimulatorWindow::appendLog(const QString &text)
{
    const QString line = QStringLiteral("%1  %2").arg(
        QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), text);
    m_logView->appendPlainText(line);
    m_logView->verticalScrollBar()->setValue(m_logView->verticalScrollBar()->maximum());
}

void SimulatorWindow::onConnectClicked()
{
    const QString host = m_hostEdit->text().trimmed();
    if (host.isEmpty()) {
        appendLog(QStringLiteral("服务器地址不能为空"));
        return;
    }
    const quint16 port = static_cast<quint16>(m_portSpin->value());
    m_tickCount = 0;
    appendLog(QStringLiteral("开始连接 %1:%2（三房间节点各建立一条 TCP 连接）").arg(host).arg(port));

    for (Room &room : m_rooms) {
        if (!room.socket) {
            continue;
        }
        room.socket->abort();
        room.buffer.clear();
        room.everConnected = false;
        room.telemetrySeq = 0;
        room.heartbeatSeq = 0;
        room.fanOn = false;
        room.lightOn = false;
        applyRoomLabels(room);
        room.socket->connectToHost(host, port);
    }
    m_timer->start(m_intervalSpin->value());
    updateConnectionStatus();
}

void SimulatorWindow::onDisconnectClicked()
{
    m_timer->stop();
    appendLog(QStringLiteral("主动断开全部房间节点连接"));
    for (Room &room : m_rooms) {
        if (!room.socket) {
            continue;
        }
        if (room.socket->state() == QAbstractSocket::ConnectingState) {
            room.socket->abort();
        } else if (room.socket->state() != QAbstractSocket::UnconnectedState) {
            room.socket->disconnectFromHost();
        }
    }
    updateConnectionStatus();
}

void SimulatorWindow::onRoomConnected(Room *room)
{
    room->everConnected = true;
    room->buffer.clear();
    if (room->online->isChecked()) {
        sendHello(*room);
        appendLog(QStringLiteral("%1：已连接，发送 hello 注册上线").arg(room->name));
    } else {
        appendLog(QStringLiteral("%1：已连接，但处于离线状态，不发送 hello").arg(room->name));
    }
    if (!m_timer->isActive()) {
        m_timer->start(m_intervalSpin->value());
    }
    updateConnectionStatus();
}

void SimulatorWindow::onRoomDisconnected(Room *room)
{
    if (room->everConnected) {
        appendLog(QStringLiteral("%1：连接已断开").arg(room->name));
    }
    room->everConnected = false;
    room->buffer.clear();
    room->fanOn = false;
    room->lightOn = false;
    applyRoomLabels(*room);
    updateConnectionStatus();
}

void SimulatorWindow::onRoomError(Room *room)
{
    appendLog(QStringLiteral("%1：网络错误 - %2").arg(room->name, room->socket->errorString()));
    updateConnectionStatus();
}

void SimulatorWindow::onRoomReadyRead(Room *room)
{
    if (!room->socket) {
        return;
    }
    room->buffer.append(room->socket->readAll());
    if (room->buffer.size() > 64 * 1024) {
        room->buffer.clear();
        appendLog(QStringLiteral("%1：接收缓冲超过 64KB，已清空").arg(room->name));
    }
    while (true) {
        const int newlineIndex = room->buffer.indexOf('\n');
        if (newlineIndex < 0) {
            break;
        }
        const QByteArray line = room->buffer.left(newlineIndex);
        room->buffer.remove(0, newlineIndex + 1);
        if (!line.trimmed().isEmpty()) {
            handleLine(room, line);
        }
    }
}

void SimulatorWindow::handleLine(Room *room, const QByteArray &line)
{
    QJsonObject object;
    QString error;
    if (!Protocol::decodeLine(line, &object, &error)) {
        appendLog(QStringLiteral("%1：收到无法解析的报文 - %2").arg(room->name, error));
        return;
    }
    const QString type = object.value(QStringLiteral("type")).toString();
    if (type == QLatin1String(Protocol::Type::Control)) {
        handleControl(room, object);
    } else {
        appendLog(QStringLiteral("%1：收到未处理的消息类型 %2").arg(room->name, type));
    }
}

void SimulatorWindow::handleControl(Room *room, const QJsonObject &object)
{
    QString deviceId;
    QString command;
    qint64 seq = 0;
    qint64 timestamp = 0;
    QJsonObject params;
    QString error;
    if (!Protocol::parseControl(object, &deviceId, &seq, &timestamp, &command, &params, &error)) {
        appendLog(QStringLiteral("%1：控制报文无效 - %2").arg(room->name, error));
        return;
    }
    Q_UNUSED(timestamp)

    if (deviceId != room->id) {
        appendLog(QStringLiteral("%1：控制命令设备标识（%2）与连接不一致，已忽略").arg(room->name, deviceId));
        return;
    }
    if (!room->online->isChecked()) {
        appendLog(QStringLiteral("%1：忽略控制命令 seq=%2 %3（设备处于离线状态，不应答）")
                      .arg(room->name)
                      .arg(seq)
                      .arg(command));
        return;
    }
    if (!m_ackCheck->isChecked()) {
        appendLog(QStringLiteral("%1：忽略控制命令 seq=%2 %3（已关闭自动应答，用于测试超时重发）")
                      .arg(room->name)
                      .arg(seq)
                      .arg(command));
        return;
    }

    const bool hasOn = params.contains(QStringLiteral("on")) && params.value(QStringLiteral("on")).isBool();
    const bool on = params.value(QStringLiteral("on")).toBool();
    bool ok = true;
    QString detail;

    if (command == QLatin1String(Protocol::Command::SetFan)) {
        if (!hasOn) {
            ok = false;
            detail = QStringLiteral("缺少布尔参数 on");
        } else {
            room->fanOn = on;
            detail = on ? QStringLiteral("风扇已开启") : QStringLiteral("风扇已关闭");
        }
    } else if (command == QLatin1String(Protocol::Command::SetLight)) {
        if (!hasOn) {
            ok = false;
            detail = QStringLiteral("缺少布尔参数 on");
        } else {
            room->lightOn = on;
            detail = on ? QStringLiteral("灯光已开启") : QStringLiteral("灯光已关闭");
        }
    } else {
        ok = false;
        detail = QStringLiteral("不支持的命令：%1").arg(command);
    }

    if (ok) {
        applyRoomLabels(*room);
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    sendJson(*room, Protocol::makeAck(deviceId, seq, now, command, ok, detail));
    appendLog(QStringLiteral("%1：收到控制 seq=%2 %3 → 应答 %4（%5）")
                  .arg(room->name)
                  .arg(seq)
                  .arg(command, ok ? QStringLiteral("ok") : QStringLiteral("error"), detail));
}

bool SimulatorWindow::sendJson(Room &room, const QJsonObject &object)
{
    if (!room.socket || room.socket->state() != QAbstractSocket::ConnectedState) {
        return false;
    }
    const QByteArray payload = Protocol::encodeLine(object);
    const qint64 written = room.socket->write(payload);
    if (written != payload.size()) {
        appendLog(QStringLiteral("%1：报文写入 socket 失败 - %2").arg(room.name, room.socket->errorString()));
        return false;
    }
    return true;
}

void SimulatorWindow::sendHello(Room &room)
{
    sendJson(room, Protocol::makeHello(room.id, QDateTime::currentMSecsSinceEpoch()));
}

void SimulatorWindow::sendTelemetry(Room &room, double temperature, double humidity, int light)
{
    ++room.telemetrySeq;
    sendJson(room, Protocol::makeTelemetry(room.id, room.telemetrySeq, QDateTime::currentMSecsSinceEpoch(),
                                           temperature, humidity, static_cast<double>(light)));
}

void SimulatorWindow::sendHeartbeat(Room &room)
{
    ++room.heartbeatSeq;
    sendJson(room, Protocol::makeHeartbeat(room.id, room.heartbeatSeq, QDateTime::currentMSecsSinceEpoch()));
}

void SimulatorWindow::sendOffline(Room &room)
{
    ++room.telemetrySeq;
    sendJson(room, Protocol::makeOffline(room.id, room.telemetrySeq, QDateTime::currentMSecsSinceEpoch()));
}

void SimulatorWindow::onTick()
{
    if (m_pauseCheck->isChecked()) {
        return;
    }
    ++m_tickCount;
    QStringList summary;
    for (Room &room : m_rooms) {
        if (!room.socket || room.socket->state() != QAbstractSocket::ConnectedState
            || !room.online->isChecked()) {
            continue;
        }
        double temperature = room.temperature->value();
        double humidity = room.humidity->value();
        double lightValue = room.light->value();
        if (m_jitterCheck->isChecked()) {
            temperature += (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * 0.4;
            humidity += (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * 1.5;
            lightValue += (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * 15.0;
        }
        temperature = qBound(-50.0, std::round(temperature * 10.0) / 10.0, 100.0);
        humidity = qBound(0.0, std::round(humidity * 10.0) / 10.0, 100.0);
        const int light = qBound(0, static_cast<int>(std::llround(lightValue)), 200000);

        sendTelemetry(room, temperature, humidity, light);
        summary << QStringLiteral("%1 %2℃/%3%/%4lx")
                       .arg(room.name)
                       .arg(temperature, 0, 'f', 1)
                       .arg(humidity, 0, 'f', 1)
                       .arg(light);
        if (m_tickCount % 3 == 0) {
            sendHeartbeat(room);
        }
    }
    if (!summary.isEmpty()) {
        appendLog(QStringLiteral("第 %1 次上报：%2").arg(m_tickCount).arg(summary.join(QStringLiteral("；"))));
    }
}

void SimulatorWindow::onRoomOnlineToggled(const QString &deviceId, bool checked)
{
    Room *room = findRoom(deviceId);
    if (!room || !room->socket || room->socket->state() != QAbstractSocket::ConnectedState) {
        return;
    }
    if (checked) {
        room->telemetrySeq = 0;
        room->heartbeatSeq = 0;
        room->fanOn = false;
        room->lightOn = false;
        applyRoomLabels(*room);
        sendHello(*room);
        appendLog(QStringLiteral("%1：重新上线，发送 hello 注册").arg(room->name));
    } else {
        sendOffline(*room);
        appendLog(QStringLiteral("%1：切换为离线，发送 offline 通知").arg(room->name));
    }
}
