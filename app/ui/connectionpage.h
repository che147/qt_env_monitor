#ifndef CONNECTIONPAGE_H
#define CONNECTIONPAGE_H

#include <QWidget>

class ConnectionEventModel;
class ConnectionTimelineWidget;
class QLabel;
class QTableView;

// 拓展页：连接状态与断线重连可视化。
// 上半部分为三房间最近 3 分钟连接状态时间线，下半部分为连接状态迁移事件表。
class ConnectionPage : public QWidget
{
    Q_OBJECT
public:
    explicit ConnectionPage(QWidget *parent = nullptr);

    void recordStatusChange(const QString &deviceId, bool online, const QString &eventType,
                            const QString &detail, qint64 timestampMs);
    int eventCount() const;

private:
    ConnectionTimelineWidget *m_timeline = nullptr;
    ConnectionEventModel *m_model = nullptr;
    QTableView *m_table = nullptr;
    QLabel *m_countLabel = nullptr;
};

#endif // CONNECTIONPAGE_H
