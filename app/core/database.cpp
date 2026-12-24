#include "database.h"
#include "protocol.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtDebug>

QString Database::s_filePath;

QString Database::mainConnectionName()
{
    return QStringLiteral("envmonitor_main");
}

QString Database::filePath()
{
    return s_filePath;
}

bool Database::applyPragmas(const QSqlDatabase &db, QString *error)
{
    QSqlQuery query(db);
    const QStringList statements = {
        QStringLiteral("PRAGMA journal_mode=WAL"),
        QStringLiteral("PRAGMA synchronous=NORMAL"),
        QStringLiteral("PRAGMA busy_timeout=5000"),
        QStringLiteral("PRAGMA foreign_keys=ON"),
    };
    for (const QString &sql : statements) {
        if (!query.exec(sql)) {
            if (error) {
                *error = QStringLiteral("执行 %1 失败：%2").arg(sql, query.lastError().text());
            }
            return false;
        }
    }
    return true;
}

bool Database::createSchema(QSqlDatabase &db, QString *error)
{
    const QStringList statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS telemetry ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " ts TEXT NOT NULL,"
            " device_id TEXT NOT NULL,"
            " temperature REAL NOT NULL,"
            " humidity REAL NOT NULL,"
            " light REAL NOT NULL)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_telemetry_device_ts"
            " ON telemetry(device_id, ts)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS threshold_config ("
            " device_id TEXT NOT NULL,"
            " sensor TEXT NOT NULL,"
            " low REAL NOT NULL,"
            " high REAL NOT NULL,"
            " updated_at TEXT NOT NULL,"
            " PRIMARY KEY (device_id, sensor))"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS command_log ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " ts TEXT NOT NULL,"
            " device_id TEXT NOT NULL,"
            " command TEXT NOT NULL,"
            " params TEXT,"
            " seq INTEGER NOT NULL,"
            " status TEXT NOT NULL,"
            " detail TEXT)"),
    };
    QSqlQuery query(db);
    for (const QString &sql : statements) {
        if (!query.exec(sql)) {
            if (error) {
                *error = QStringLiteral("建表失败：%1").arg(query.lastError().text());
            }
            return false;
        }
    }
    return true;
}

bool Database::seedDefaultThresholds(QSqlDatabase &db, QString *error)
{
    QSqlQuery countQuery(db);
    if (!countQuery.exec(QStringLiteral("SELECT COUNT(*) FROM threshold_config")) || !countQuery.next()) {
        if (error) {
            *error = QStringLiteral("查询阈值记录失败：%1").arg(countQuery.lastError().text());
        }
        return false;
    }
    if (countQuery.value(0).toInt() > 0) {
        return true;
    }

    struct DefaultThreshold {
        const char *sensor;
        double low;
        double high;
    };
    const DefaultThreshold defaults[] = {
        {"temperature", 18.0, 30.0},
        {"humidity", 30.0, 75.0},
        {"light", 100.0, 800.0},
    };
    const QString now = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));

    QSqlQuery insertQuery(db);
    insertQuery.prepare(QStringLiteral(
        "INSERT INTO threshold_config (device_id, sensor, low, high, updated_at)"
        " VALUES (?, ?, ?, ?, ?)"));
    const auto devices = Protocol::defaultDevices();
    for (const auto &device : devices) {
        for (const auto &item : defaults) {
            insertQuery.addBindValue(device.id);
            insertQuery.addBindValue(QString::fromLatin1(item.sensor));
            insertQuery.addBindValue(item.low);
            insertQuery.addBindValue(item.high);
            insertQuery.addBindValue(now);
            if (!insertQuery.exec()) {
                if (error) {
                    *error = QStringLiteral("写入默认阈值失败：%1").arg(insertQuery.lastError().text());
                }
                return false;
            }
        }
    }
    return true;
}

bool Database::open(const QString &filePath, QString *error)
{
    close();

    const QFileInfo info(filePath);
    if (!QDir().mkpath(info.absolutePath())) {
        if (error) {
            *error = QStringLiteral("无法创建数据目录：%1").arg(info.absolutePath());
        }
        return false;
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), mainConnectionName());
    db.setDatabaseName(filePath);
    if (!db.open()) {
        if (error) {
            *error = QStringLiteral("打开数据库失败：%1").arg(db.lastError().text());
        }
        return false;
    }
    if (!applyPragmas(db, error)) {
        return false;
    }
    if (!createSchema(db, error)) {
        return false;
    }
    if (!seedDefaultThresholds(db, error)) {
        return false;
    }
    s_filePath = filePath;
    return true;
}

void Database::close()
{
    const QString connectionName = mainConnectionName();
    if (QSqlDatabase::contains(connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(connectionName);
    }
    s_filePath.clear();
}
