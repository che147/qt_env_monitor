#include "tcpserver.h"
#include "protocol.h"

#include <QDateTime>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonValue>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

namespace {

QString compactJson(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QString summarizeParams(const QJsonObject &params)
{
    QStringList parts;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it) {
        const QJsonValue value = it.value();
        if (value.isBool()) {
            parts << QStringLiteral("%1=%2").arg(it.key(), value.toBool() ? QStringLiteral("true")
                                                                          : QStringLiteral("false"));
        } else {
            parts << QStringLiteral("%1=%2").arg(it.key(), value.toVariant().toString());
        }
    }
    return parts.isEmpty() ? QStringLiteral("{}") : QLatin1Char('{') + parts.join(QStringLiteral(", "))
                                                                      + QLatin1Char('}');
}

} // namespace

TcpServer::TcpServer(QObject *parent)
    : QObject(parent)
{
    const auto infos = Protocol::defaultDevices();
    for (const auto &info : infos) {
        DeviceState state;
        state.id = info.id;
        state.name = info.name;
        m_devices.insert(info.id, state);
    }

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &TcpServer::onNewConnection);

    m_watchdog = new QTimer(this);
    m_watchdog->setInterval(1000);
    connect(m_watchdog, &QTimer::timeout, this, &TcpServer::onWatchdog);
}

TcpServer::~TcpServer()
{
    stop();
    qDeleteAll(m_pending);
    m_pending.clear();
}

bool TcpServer::listen(quint16 port)
{
    if (m_server->isListening()) {
        return true;
    }
    if (!m_server->listen(QHostAddress::LocalHost, port)) {
        emit serverError(QStringLiteral("服务端监听 127.0.0.1:%1 失败：%2")
                             .arg(port)
                             .arg(m_server->errorString()));
        return false;
    }
    m_watchdog->start();
    log(QStringLiteral("系统"), QStringLiteral("服务端"), QStringLiteral("启动"),
        QStringLiteral("服务已监听 127.0.0.1:%1").arg(m_server->serverPort()));
    return true;
}

void TcpServer::stop()
{
    m_watchdog->stop();
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
        if (it.value()->socket) {
            it.value()->socket->disconnect(this);
            it.value()->socket->close();
            it.value()->socket->deleteLater();
        }
        delete it.value();
    }
    m_clients.clear();
    m_deviceSessions.clear();
    for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
        if (it.value()->timer) {
            it.value()->timer->stop();
            it.value()->timer->deleteLater();
        }
        delete it.value();
    }
    m_pending.clear();
    if (m_server->isListening()) {
        m_server->close();
    }
}

quint16 TcpServer::serverPort() const
{
    return m_server->serverPort();
}

bool TcpServer::isListening() const
{
    return m_server->isListening();
}

QVector<DeviceState> TcpServer::devices() const
{
    QVector<DeviceState> result;
    const auto infos = Protocol::defaultDevices();
    for (const auto &info : infos) {
        result.append(m_devices.value(info.id));
    }
    return result;
}

bool TcpServer::hasPendingCommand(const QString &deviceId, const QString &command) const
{
    for (auto it = m_pending.constBegin(); it != m_pending.constEnd(); ++it) {
        if (it.value()->deviceId == deviceId && it.value()->command == command) {
            return true;
        }
    }
    return false;
}

TcpServer::ClientSession *TcpServer::sessionForDevice(const QString &deviceId) const
{
    return m_deviceSessions.value(deviceId, nullptr);
}

void TcpServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        auto *session = new ClientSession;
        session->socket = socket;
        m_clients.insert(socket, session);
        connect(socket, &QTcpSocket::readyRead, this, &TcpServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &TcpServer::onDisconnected);
        log(QStringLiteral("系统"), QStringLiteral("客户端"), QStringLiteral("连接"),
            QStringLiteral("新连接接入：%1:%2")
                .arg(socket->peerAddress().toString())
                .arg(socket->peerPort()));
    }
}

void TcpServer::onReadyRead()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket) {
        return;
    }
    ClientSession *session = m_clients.value(socket, nullptr);
    if (!session) {
        return;
    }
    session->buffer.append(socket->readAll());
    if (session->buffer.size() > 64 * 1024) {
        log(QStringLiteral("系统"), QStringLiteral("客户端"), QStringLiteral("异常"),
            QStringLiteral("接收缓冲超过 64KB，断开连接"));
        session->buffer.clear();
        socket->disconnectFromHost();
        return;
    }
    // 按换行拆包，处理 TCP 粘包与半包
    while (true) {
        const int newlineIndex = session->buffer.indexOf('\n');
        if (newlineIndex < 0) {
            break;
        }
        const QByteArray line = session->buffer.left(newlineIndex);
        session->buffer.remove(0, newlineIndex + 1);
        if (line.trimmed().isEmpty()) {
            continue;
        }
        handleLine(session, line);
    }
}

void TcpServer::onDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket) {
        return;
    }
    ClientSession *session = m_clients.take(socket);
    if (!session) {
        return;
    }
    if (!session->deviceId.isEmpty()) {
        // 仅当映射仍指向当前会话时才标记离线，避免重复连接时误伤新会话
        if (m_deviceSessions.value(session->deviceId) == session) {
            m_deviceSessions.remove(session->deviceId);
            markOffline(session->deviceId, QStringLiteral("连接断开"));
        }
    } else {
        log(QStringLiteral("系统"), QStringLiteral("客户端"), QStringLiteral("断开"),
            QStringLiteral("未注册客户端连接断开"));
    }
    delete session;
    socket->deleteLater();
}

void TcpServer::handleLine(ClientSession *session, const QByteArray &line)
{
    QJsonObject object;
    QString error;
    if (!Protocol::decodeLine(line, &object, &error)) {
        log(QStringLiteral("系统"), QStringLiteral("未知设备"), QStringLiteral("解析错误"), error,
            QString::fromUtf8(line.left(200)));
        return;
    }

    const QString type = object.value(QStringLiteral("type")).toString();
    const QString deviceId = object.value(QStringLiteral("device_id")).toString();

    if (type == QLatin1String(Protocol::Type::Hello)) {
        handleHello(session, object);
        return;
    }

    if (session->deviceId.isEmpty()) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("拒绝"),
            QStringLiteral("未发送 hello 注册的设备报文（type=%1），已忽略").arg(type),
            compactJson(object));
        return;
    }
    if (deviceId != session->deviceId) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("拒绝"),
            QStringLiteral("报文 device_id 与已注册连接（%1）不一致，已忽略")
                .arg(session->deviceId),
            compactJson(object));
        return;
    }

    if (type == QLatin1String(Protocol::Type::Telemetry)) {
        handleTelemetry(session, object);
    } else if (type == QLatin1String(Protocol::Type::Heartbeat)) {
        handleHeartbeat(session, object);
    } else if (type == QLatin1String(Protocol::Type::Offline)) {
        handleOffline(session, object);
    } else if (type == QLatin1String(Protocol::Type::Ack)) {
        handleAck(session, object);
    } else {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("未知类型"),
            QStringLiteral("收到未知消息类型：%1，已忽略").arg(type), compactJson(object));
    }
}

void TcpServer::handleHello(ClientSession *session, const QJsonObject &object)
{
    const QString deviceId = object.value(QStringLiteral("device_id")).toString();
    if (!Protocol::isKnownDevice(deviceId)) {
        log(QStringLiteral("系统"), deviceId, QStringLiteral("拒绝"),
            QStringLiteral("未注册的设备标识，拒绝上线"), compactJson(object));
        return;
    }

    // 同一设备重复连接：先把会话映射切到新连接，再关闭旧连接，
    // 避免旧连接断开时被误判为设备离线、产生“离线→恢复”的抖动事件
    ClientSession *oldSession = m_deviceSessions.value(deviceId, nullptr);
    if (oldSession && oldSession != session) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("重连"),
            QStringLiteral("设备发起新连接，旧连接已关闭"));
    }

    session->deviceId = deviceId;
    m_deviceSessions.insert(deviceId, session);
    m_lastSeq.insert(deviceId, 0);

    DeviceState &state = m_devices[deviceId];
    state.online = true;
    state.lastSeenMs = QDateTime::currentMSecsSinceEpoch();
    state.fanOn = false;
    state.lightOn = false;

    if (oldSession && oldSession != session && oldSession->socket) {
        oldSession->socket->disconnectFromHost();
    }

    emit deviceUpdated(deviceId);
    emit deviceOnlineChanged(deviceId, true, QStringLiteral("hello 注册上线"));
    log(QStringLiteral("上行"), state.name, QStringLiteral("上线"),
        QStringLiteral("%1（%2）注册上线，连接 %3:%4")
            .arg(state.name, deviceId)
            .arg(session->socket ? session->socket->peerAddress().toString() : QString())
            .arg(session->socket ? session->socket->peerPort() : 0),
        compactJson(object));
}

void TcpServer::handleTelemetry(ClientSession *session, const QJsonObject &object)
{
    Q_UNUSED(session)

    QString deviceId;
    qint64 seq = 0;
    qint64 timestamp = 0;
    Protocol::TelemetryPayload payload;
    QString error;
    if (!Protocol::parseTelemetry(object, &deviceId, &seq, &timestamp, &payload, &error)) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("非法遥测"), error,
            compactJson(object));
        return;
    }

    // 重复/乱序报文过滤：seq 必须递增
    const qint64 lastSeq = m_lastSeq.value(deviceId, 0);
    if (seq <= lastSeq) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("重复报文"),
            QStringLiteral("seq=%1 不大于已处理 seq=%2，已忽略，避免重复入库")
                .arg(seq)
                .arg(lastSeq),
            compactJson(object));
        return;
    }
    m_lastSeq.insert(deviceId, seq);

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    DeviceState &state = m_devices[deviceId];
    const bool wasOffline = !state.online;
    state.online = true;
    state.lastSeenMs = now;
    state.hasTelemetry = true;
    state.temperature = payload.temperature;
    state.humidity = payload.humidity;
    state.light = payload.light;

    emit deviceUpdated(deviceId);
    if (wasOffline) {
        emit deviceOnlineChanged(deviceId, true, QStringLiteral("收到遥测，设备恢复在线"));
        log(QStringLiteral("上行"), state.name, QStringLiteral("恢复在线"),
            QStringLiteral("收到遥测数据，设备恢复在线"));
    }

    const QString summary = QStringLiteral("seq=%1 温度=%2℃ 湿度=%3% 光照=%4lx")
                                .arg(seq)
                                .arg(payload.temperature, 0, 'f', 1)
                                .arg(payload.humidity, 0, 'f', 1)
                                .arg(payload.light, 0, 'f', 0);
    log(QStringLiteral("上行"), state.name, QStringLiteral("遥测"), summary, compactJson(object));

    emit telemetryReceived(deviceId, payload.temperature, payload.humidity, payload.light, now);
}

void TcpServer::handleHeartbeat(ClientSession *session, const QJsonObject &object)
{
    Q_UNUSED(session)

    const QString deviceId = object.value(QStringLiteral("device_id")).toString();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    DeviceState &state = m_devices[deviceId];
    const bool wasOffline = !state.online;
    state.online = true;
    state.lastSeenMs = now;
    if (wasOffline) {
        emit deviceOnlineChanged(deviceId, true, QStringLiteral("收到心跳，设备恢复在线"));
    }
    emit deviceUpdated(deviceId);

    log(QStringLiteral("上行"), state.name, QStringLiteral("心跳"),
        QStringLiteral("seq=%1 心跳正常").arg(static_cast<qint64>(object.value(QStringLiteral("seq")).toDouble())),
        compactJson(object));
}

void TcpServer::handleOffline(ClientSession *session, const QJsonObject &object)
{
    Q_UNUSED(session)

    const QString deviceId = object.value(QStringLiteral("device_id")).toString();
    markOffline(deviceId, QStringLiteral("设备主动上报离线"));
    log(QStringLiteral("上行"), Protocol::deviceName(deviceId), QStringLiteral("离线通知"),
        QStringLiteral("设备上报离线"), compactJson(object));
}

void TcpServer::handleAck(ClientSession *session, const QJsonObject &object)
{
    Q_UNUSED(session)

    QString deviceId;
    qint64 seq = 0;
    qint64 timestamp = 0;
    QString command;
    QString detail;
    bool ok = false;
    QString error;
    if (!Protocol::parseAck(object, &deviceId, &seq, &timestamp, &command, &ok, &detail, &error)) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("非法应答"), error,
            compactJson(object));
        return;
    }

    PendingCommand *pending = m_pending.value(seq, nullptr);
    if (!pending) {
        log(QStringLiteral("上行"), Protocol::deviceName(deviceId), QStringLiteral("应答"),
            QStringLiteral("seq=%1 未匹配到待应答命令，已忽略").arg(seq), compactJson(object));
        return;
    }
    if (pending->deviceId != deviceId) {
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("应答"),
            QStringLiteral("seq=%1 设备标识与待应答命令不一致，已忽略").arg(seq),
            compactJson(object));
        return;
    }

    if (pending->timer) {
        pending->timer->stop();
    }

    log(QStringLiteral("上行"), Protocol::deviceName(deviceId), QStringLiteral("应答"),
        QStringLiteral("seq=%1 %2 应答 %3%4")
            .arg(seq)
            .arg(command, ok ? QStringLiteral("ok") : QStringLiteral("error"),
                 detail.isEmpty() ? QString() : QStringLiteral("：") + detail),
        compactJson(object));

    const QString resultDetail = ok ? (detail.isEmpty() ? QStringLiteral("设备执行成功") : detail)
                                    : (detail.isEmpty() ? QStringLiteral("设备返回错误") : detail);

    if (ok) {
        DeviceState &state = m_devices[deviceId];
        bool changed = false;
        const QJsonValue onValue = pending->params.value(QStringLiteral("on"));
        if (command == QLatin1String(Protocol::Command::SetFan) && onValue.isBool()) {
            state.fanOn = onValue.toBool();
            changed = true;
        } else if (command == QLatin1String(Protocol::Command::SetLight) && onValue.isBool()) {
            state.lightOn = onValue.toBool();
            changed = true;
        }
        if (changed) {
            emit deviceUpdated(deviceId);
        }
    }

    finishCommand(seq, ok ? QStringLiteral("ok") : QStringLiteral("error"), resultDetail);
}

void TcpServer::markOffline(const QString &deviceId, const QString &reason)
{
    auto it = m_devices.find(deviceId);
    if (it == m_devices.end()) {
        return;
    }
    DeviceState &state = it.value();
    if (!state.online) {
        return;
    }
    state.online = false;
    failPendingForDevice(deviceId, QStringLiteral("设备离线（%1）").arg(reason),
                         QStringLiteral("offline"));
    emit deviceUpdated(deviceId);
    emit deviceOnlineChanged(deviceId, false, reason);
    log(QStringLiteral("系统"), state.name, QStringLiteral("设备离线"), reason);
}

void TcpServer::failPendingForDevice(const QString &deviceId, const QString &reason, const QString &status)
{
    const QList<qint64> seqs = m_pending.keys();
    for (qint64 seq : seqs) {
        PendingCommand *pending = m_pending.value(seq, nullptr);
        if (!pending || pending->deviceId != deviceId) {
            continue;
        }
        const QString command = pending->command;
        log(QStringLiteral("系统"), Protocol::deviceName(deviceId), QStringLiteral("命令失败"),
            QStringLiteral("seq=%1 %2 未完成：%3").arg(seq).arg(command, reason));
        finishCommand(seq, status, reason);
    }
}

void TcpServer::onWatchdog()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        const DeviceState &state = it.value();
        if (state.online && state.lastSeenMs > 0
            && now - state.lastSeenMs >= Protocol::HeartbeatTimeoutMs) {
            markOffline(it.key(), QStringLiteral("超过 %1 秒未收到遥测/心跳，判定心跳超时")
                                      .arg(Protocol::HeartbeatTimeoutMs / 1000));
        }
    }
}

bool TcpServer::sendControl(const QString &deviceId, const QString &command, const QJsonObject &params)
{
    const auto stateIt = m_devices.constFind(deviceId);
    if (stateIt == m_devices.constEnd()) {
        emit serverError(QStringLiteral("未知设备：%1").arg(deviceId));
        return false;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString paramsJson = QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact));

    ClientSession *session = sessionForDevice(deviceId);
    if (!stateIt.value().online || !session || !session->socket
        || session->socket->state() != QAbstractSocket::ConnectedState) {
        log(QStringLiteral("系统"), stateIt.value().name, QStringLiteral("命令未发送"),
            QStringLiteral("%1 离线，%2 命令未下发").arg(stateIt.value().name, command),
            paramsJson);
        emit commandFinished(0, deviceId, command, paramsJson, QStringLiteral("offline"),
                             QStringLiteral("设备离线，命令未发送"), now);
        return false;
    }

    const qint64 seq = m_nextSeq++;
    const QJsonObject control = Protocol::makeControl(deviceId, seq, now, command, params);
    if (!sendJson(session, control)) {
        log(QStringLiteral("系统"), stateIt.value().name, QStringLiteral("命令发送失败"),
            QStringLiteral("seq=%1 %2 写入 socket 失败").arg(seq).arg(command));
        emit commandFinished(seq, deviceId, command, paramsJson, QStringLiteral("offline"),
                             QStringLiteral("命令发送失败"), now);
        return false;
    }

    auto *pending = new PendingCommand;
    pending->seq = seq;
    pending->deviceId = deviceId;
    pending->command = command;
    pending->params = params;
    pending->paramsJson = paramsJson;
    pending->retries = 0;
    pending->timer = new QTimer(this);
    pending->timer->setSingleShot(true);
    pending->timer->setInterval(Protocol::AckTimeoutMs);
    connect(pending->timer, &QTimer::timeout, this, [this, seq]() { onCommandTimeout(seq); });
    pending->timer->start();
    m_pending.insert(seq, pending);

    log(QStringLiteral("下行"), stateIt.value().name, QStringLiteral("控制命令"),
        QStringLiteral("seq=%1 下发 %2 %3").arg(seq).arg(command, summarizeParams(params)),
        compactJson(control));
    emit commandSent(seq, deviceId, command, paramsJson, now);
    return true;
}

void TcpServer::onCommandTimeout(qint64 seq)
{
    PendingCommand *pending = m_pending.value(seq, nullptr);
    if (!pending) {
        return;
    }
    if (pending->retries < Protocol::AckMaxRetries) {
        pending->retries++;
        ClientSession *session = sessionForDevice(pending->deviceId);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const QJsonObject control =
            Protocol::makeControl(pending->deviceId, seq, now, pending->command, pending->params);
        const bool sent = session && sendJson(session, control);
        log(QStringLiteral("下行"), Protocol::deviceName(pending->deviceId),
            QStringLiteral("命令重发"),
            QStringLiteral("seq=%1 %2 第 %3 次重发%4")
                .arg(seq)
                .arg(pending->command)
                .arg(pending->retries)
                .arg(sent ? QString() : QStringLiteral("（发送失败）")),
            compactJson(control));
        if (pending->timer) {
            pending->timer->start();
        }
        return;
    }

    const QString device = Protocol::deviceName(pending->deviceId);
    const QString command = pending->command;
    log(QStringLiteral("系统"), device, QStringLiteral("命令超时"),
        QStringLiteral("seq=%1 %2 应答超时，已重发 %3 次，命令失败")
            .arg(seq)
            .arg(command)
            .arg(pending->retries));
    finishCommand(seq, QStringLiteral("timeout"),
                  QStringLiteral("应答超时（已重发 %1 次）").arg(pending->retries));
}

void TcpServer::finishCommand(qint64 seq, const QString &status, const QString &detail)
{
    PendingCommand *pending = m_pending.take(seq);
    if (!pending) {
        return;
    }
    if (pending->timer) {
        pending->timer->stop();
        pending->timer->deleteLater();
    }
    const QString deviceId = pending->deviceId;
    const QString command = pending->command;
    const QString paramsJson = pending->paramsJson;
    delete pending;

    emit commandFinished(seq, deviceId, command, paramsJson, status, detail,
                         QDateTime::currentMSecsSinceEpoch());
}

bool TcpServer::sendJson(const ClientSession *session, const QJsonObject &object)
{
    if (!session || !session->socket) {
        return false;
    }
    if (session->socket->state() != QAbstractSocket::ConnectedState) {
        return false;
    }
    const QByteArray payload = Protocol::encodeLine(object);
    return session->socket->write(payload) == payload.size();
}

void TcpServer::log(const QString &direction, const QString &device, const QString &type,
                    const QString &summary, const QString &raw)
{
    emit logEntry(Protocol::formatLogTime(QDateTime::currentMSecsSinceEpoch()), direction, device,
                  type, summary, raw);
}
