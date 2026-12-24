#ifndef CONNTIMELINEWIDGET_H
#define CONNTIMELINEWIDGET_H

#include <QPair>
#include <QString>
#include <QVector>
#include <QWidget>

class QTimer;

// 断线重连可视化控件：按房间绘制最近 3 分钟在线/离线状态时间线。
// 绿色条表示在线，红色条表示离线间隙，灰色条表示尚未成功连接过；状态迁移点为竖线标记。
class ConnectionTimelineWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ConnectionTimelineWidget(QWidget *parent = nullptr);

    void setRooms(const QVector<QPair<QString, QString>> &rooms);
    void addPoint(const QString &deviceId, qint64 timestampMs, bool online);
    void clearPoints();

    int windowSeconds() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct RoomTrack {
        QString id;
        QString name;
        QVector<QPair<qint64, bool>> points; // (时间戳毫秒, 在线状态) 仅记录状态迁移点
    };

    RoomTrack *findTrack(const QString &deviceId);
    static QString formatClock(qint64 timestampMs);

    QVector<RoomTrack> m_rooms;
    QTimer *m_clockTimer = nullptr;
    qint64 m_windowMs = 180000; // 最近 3 分钟滚动窗口
};

#endif // CONNTIMELINEWIDGET_H
