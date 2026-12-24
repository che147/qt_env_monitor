#ifndef DATABASEWORKER_H
#define DATABASEWORKER_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QString>

// 运行在独立 QThread 中的数据库写入对象：
// 遥测入库、命令记录入库都是磁盘 I/O，放到工作线程避免阻塞界面线程。
// 使用独立 SQLite 连接（WAL 模式下与主线程连接并发读写）。
class DatabaseWorker : public QObject
{
    Q_OBJECT
public:
    explicit DatabaseWorker(const QString &dbPath, QObject *parent = nullptr);
    ~DatabaseWorker() override;

public slots:
    void initialize();
    void insertTelemetry(const QString &deviceId, double temperature, double humidity, double light,
                         qint64 timestampMs);
    void insertCommandLog(const QString &deviceId, const QString &command, const QString &paramsJson,
                          qint64 seq, const QString &status, const QString &detail, qint64 timestampMs);

signals:
    void initialized();
    void storageError(const QString &message);

private:
    void reportError(const QString &context, const QSqlError &error);

    QString m_dbPath;
    QSqlDatabase m_db;
};

#endif // DATABASEWORKER_H
