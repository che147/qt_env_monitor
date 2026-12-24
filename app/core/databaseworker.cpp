#include "databaseworker.h"
#include "database.h"
#include "protocol.h"

#include <QSqlQuery>
#include <QVariant>

DatabaseWorker::DatabaseWorker(const QString &dbPath, QObject *parent)
    : QObject(parent)
    , m_dbPath(dbPath)
{
}

DatabaseWorker::~DatabaseWorker()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

void DatabaseWorker::initialize()
{
    const QString connectionName = QStringLiteral("envmonitor_worker");
    if (QSqlDatabase::contains(connectionName)) {
        m_db = QSqlDatabase::database(connectionName, false);
    } else {
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        m_db.setDatabaseName(m_dbPath);
    }
    if (!m_db.open()) {
        emit storageError(QStringLiteral("写库线程打开数据库失败：%1").arg(m_db.lastError().text()));
        return;
    }
    QString error;
    if (!Database::applyPragmas(m_db, &error)) {
        emit storageError(error);
        return;
    }
    emit initialized();
}

void DatabaseWorker::insertTelemetry(const QString &deviceId, double temperature, double humidity,
                                     double light, qint64 timestampMs)
{
    if (!m_db.isOpen()) {
        emit storageError(QStringLiteral("写库线程数据库未就绪，遥测数据未保存"));
        return;
    }
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT INTO telemetry (ts, device_id, temperature, humidity, light) VALUES (?, ?, ?, ?, ?)"));
    query.addBindValue(Protocol::formatTimestamp(timestampMs));
    query.addBindValue(deviceId);
    query.addBindValue(temperature);
    query.addBindValue(humidity);
    query.addBindValue(light);
    if (!query.exec()) {
        reportError(QStringLiteral("写入遥测记录"), query.lastError());
    }
}

void DatabaseWorker::insertCommandLog(const QString &deviceId, const QString &command,
                                      const QString &paramsJson, qint64 seq, const QString &status,
                                      const QString &detail, qint64 timestampMs)
{
    if (!m_db.isOpen()) {
        emit storageError(QStringLiteral("写库线程数据库未就绪，命令记录未保存"));
        return;
    }
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT INTO command_log (ts, device_id, command, params, seq, status, detail)"
        " VALUES (?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(Protocol::formatTimestamp(timestampMs));
    query.addBindValue(deviceId);
    query.addBindValue(command);
    query.addBindValue(paramsJson);
    query.addBindValue(seq);
    query.addBindValue(status);
    query.addBindValue(detail);
    if (!query.exec()) {
        reportError(QStringLiteral("写入命令记录"), query.lastError());
    }
}

void DatabaseWorker::reportError(const QString &context, const QSqlError &error)
{
    emit storageError(QStringLiteral("%1失败：%2").arg(context, error.text()));
}
