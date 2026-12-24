#ifndef DATABASE_H
#define DATABASE_H

#include <QSqlDatabase>
#include <QString>

// 主线程数据库连接：负责建表、初始阈值种子数据，以及界面层的查询。
// 遥测与命令记录的写入由 DatabaseWorker 在独立线程使用另一个连接完成。
class Database
{
public:
    static QString mainConnectionName();

    static bool open(const QString &filePath, QString *error = nullptr);
    static void close();
    static QString filePath();

    // 在指定连接上设置 SQLite WAL 与忙等待超时，允许多线程连接并发读写
    static bool applyPragmas(const QSqlDatabase &db, QString *error = nullptr);

    static bool createSchema(QSqlDatabase &db, QString *error = nullptr);
    static bool seedDefaultThresholds(QSqlDatabase &db, QString *error = nullptr);

private:
    static QString s_filePath;
};

#endif // DATABASE_H
