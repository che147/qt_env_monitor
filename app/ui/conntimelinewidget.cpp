#include "conntimelinewidget.h"

#include <QDateTime>
#include <QFontMetrics>
#include <QPainter>
#include <QTimer>

ConnectionTimelineWidget::ConnectionTimelineWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(190);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_clockTimer = new QTimer(this);
    m_clockTimer->setInterval(500);
    connect(m_clockTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clockTimer->start();
}

int ConnectionTimelineWidget::windowSeconds() const
{
    return static_cast<int>(m_windowMs / 1000);
}

void ConnectionTimelineWidget::setRooms(const QVector<QPair<QString, QString>> &rooms)
{
    m_rooms.clear();
    for (const auto &item : rooms) {
        RoomTrack track;
        track.id = item.first;
        track.name = item.second;
        m_rooms.append(track);
    }
    update();
}

ConnectionTimelineWidget::RoomTrack *ConnectionTimelineWidget::findTrack(const QString &deviceId)
{
    for (RoomTrack &track : m_rooms) {
        if (track.id == deviceId) {
            return &track;
        }
    }
    return nullptr;
}

void ConnectionTimelineWidget::addPoint(const QString &deviceId, qint64 timestampMs, bool online)
{
    RoomTrack *track = findTrack(deviceId);
    if (!track) {
        return;
    }
    if (!track->points.isEmpty()) {
        const QPair<qint64, bool> &last = track->points.last();
        if (last.second == online) {
            // 连续相同状态不重复记录，只保留状态迁移点
            return;
        }
        if (timestampMs <= last.first) {
            timestampMs = last.first + 1;
        }
    }
    track->points.append(qMakePair(timestampMs, online));
    update();
}

void ConnectionTimelineWidget::clearPoints()
{
    for (RoomTrack &track : m_rooms) {
        track.points.clear();
    }
    update();
}

QString ConnectionTimelineWidget::formatClock(qint64 timestampMs)
{
    return QDateTime::fromMSecsSinceEpoch(timestampMs).toString(QStringLiteral("HH:mm:ss"));
}

void ConnectionTimelineWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QDateTime now = QDateTime::currentDateTime();
    const qint64 windowEnd = now.toMSecsSinceEpoch();
    const qint64 windowStart = windowEnd - m_windowMs;

    QFont labelFont = font();
    labelFont.setPointSize(9);
    painter.setFont(labelFont);
    const QFontMetrics metrics(labelFont);

    // 图例（右上角）
    const int legendY = 10;
    int legendX = width() - 20;
    auto drawLegend = [&](const QString &text, const QColor &color) {
        const int textWidth = metrics.horizontalAdvance(text);
        legendX -= textWidth;
        painter.setPen(QColor(QStringLiteral("#64748b")));
        painter.drawText(legendX, legendY + 9, text);
        legendX -= 18;
        painter.setBrush(color);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(QRectF(legendX, legendY + 1, 12, 8), 2, 2);
        legendX -= 12;
    };
    drawLegend(QStringLiteral("在线"), QColor(QStringLiteral("#22c55e")));
    drawLegend(QStringLiteral("离线间隙"), QColor(QStringLiteral("#f87171")));
    drawLegend(QStringLiteral("未连接"), QColor(QStringLiteral("#cbd5e1")));

    const int leftMargin = 78;
    const int rightMargin = 18;
    const int top = 30;
    const int bottomAxisHeight = 24;
    const int plotLeft = leftMargin;
    const int plotRight = qMax(plotLeft + 40, width() - rightMargin);
    const int plotWidth = plotRight - plotLeft;
    const int rowsBottom = height() - bottomAxisHeight;
    const int rowsHeight = qMax(60, rowsBottom - top);
    const int rowHeight = m_rooms.isEmpty() ? rowsHeight : qMin(46, rowsHeight / m_rooms.size());

    auto mapX = [&](qint64 ts) -> qreal {
        const qreal ratio = static_cast<qreal>(ts - windowStart) / static_cast<qreal>(m_windowMs);
        return plotLeft + qBound<qreal>(0.0, ratio, 1.0) * plotWidth;
    };

    // 时间网格线与刻度
    for (int i = 0; i <= 4; ++i) {
        const qint64 ts = windowStart + (m_windowMs * i) / 4;
        const qreal x = mapX(ts);
        painter.setPen(QPen(QColor(QStringLiteral("#e5e7eb")), 1, Qt::DotLine));
        painter.drawLine(QPointF(x, top - 4), QPointF(x, rowsBottom));
        const QString label = formatClock(ts);
        const int textWidth = metrics.horizontalAdvance(label);
        qreal textX = x - textWidth / 2.0;
        textX = qBound<qreal>(plotLeft, textX, plotRight - textWidth);
        painter.setPen(QColor(QStringLiteral("#64748b")));
        painter.drawText(QPointF(textX, rowsBottom + 15), label);
    }
    painter.setPen(QPen(QColor(QStringLiteral("#e5e7eb")), 1));
    painter.drawLine(QPointF(plotLeft, rowsBottom), QPointF(plotRight, rowsBottom));

    // 每个房间一行
    for (int rowIndex = 0; rowIndex < m_rooms.size(); ++rowIndex) {
        const RoomTrack &track = m_rooms.at(rowIndex);
        const int rowTop = top + rowIndex * rowHeight;
        const int barHeight = 14;
        const int barY = rowTop + (rowHeight - barHeight) / 2;

        // 左侧房间名
        painter.setPen(QColor(QStringLiteral("#334155")));
        painter.setFont(labelFont);
        painter.drawText(QRectF(6, rowTop, leftMargin - 12, rowHeight), Qt::AlignVCenter | Qt::AlignLeft,
                         track.name);

        // 轨道底色
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(QStringLiteral("#f1f5f9")));
        painter.drawRoundedRect(QRectF(plotLeft, barY, plotWidth, barHeight), 3, 3);

        if (track.points.isEmpty()) {
            continue;
        }

        // 找到第一次成功在线的位置，用于区分“初始未连接”和“连接后的离线间隙”
        int firstOnlineIndex = -1;
        for (int j = 0; j < track.points.size(); ++j) {
            if (track.points.at(j).second) {
                firstOnlineIndex = j;
                break;
            }
        }

        for (int j = 0; j < track.points.size(); ++j) {
            const qint64 startTs = track.points.at(j).first;
            const qint64 endTs = (j + 1 < track.points.size()) ? track.points.at(j + 1).first : windowEnd;
            const bool online = track.points.at(j).second;
            qint64 clippedStart = qMax(startTs, windowStart);
            qint64 clippedEnd = qMin(endTs, windowEnd);
            if (clippedEnd <= clippedStart) {
                continue;
            }
            QColor color;
            if (online) {
                color = QColor(QStringLiteral("#22c55e"));
            } else if (firstOnlineIndex >= 0 && j >= firstOnlineIndex) {
                color = QColor(QStringLiteral("#f87171"));
            } else {
                color = QColor(QStringLiteral("#cbd5e1"));
            }
            const qreal x1 = mapX(clippedStart);
            const qreal x2 = mapX(clippedEnd);
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawRoundedRect(QRectF(x1 + 0.4, barY, qMax<qreal>(1.5, x2 - x1 - 0.8), barHeight), 3, 3);
        }

        // 状态迁移点竖线标记（离线红色、上线绿色）
        for (int j = 1; j < track.points.size(); ++j) {
            const qint64 ts = track.points.at(j).first;
            if (ts < windowStart || ts > windowEnd) {
                continue;
            }
            const qreal x = mapX(ts);
            const bool online = track.points.at(j).second;
            const QColor marker = online ? QColor(QStringLiteral("#15803d")) : QColor(QStringLiteral("#b91c1c"));
            painter.setPen(QPen(marker, 2));
            painter.drawLine(QPointF(x, barY - 4), QPointF(x, barY + barHeight + 4));
            painter.setBrush(marker);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(QPointF(x, barY - 6), 2.6, 2.6);
        }
    }
}
