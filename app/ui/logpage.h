#ifndef LOGPAGE_H
#define LOGPAGE_H

#include "models/logmodel.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QSortFilterProxyModel;
class QTableView;

// 通信日志页：展示上行/下行/系统日志，支持按方向过滤与清空。
class LogPage : public QWidget
{
    Q_OBJECT
public:
    explicit LogPage(QWidget *parent = nullptr);

    void appendLog(const LogRow &row);
    void clearLogs();
    int totalCount() const;
    int visibleCount() const;
    LogModel *logModel() const;
    bool exportToCsv(const QString &filePath, QString *error = nullptr) const;

private slots:
    void onFilterChanged(int index);
    void onClearClicked();
    void onExportClicked();

private:
    void updateCount();

    LogModel *m_model = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
    QTableView *m_table = nullptr;
    QComboBox *m_filterCombo = nullptr;
    QPushButton *m_clearButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_feedbackLabel = nullptr;
};

#endif // LOGPAGE_H
