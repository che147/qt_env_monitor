#ifndef HISTORYPAGE_H
#define HISTORYPAGE_H

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QLabel;
class QPushButton;
class QSqlTableModel;
class QTableView;
class QTimer;

// 历史查询页：按房间与时间范围查询 SQLite 中的遥测历史，支持表格展示与 CSV 导出。
class HistoryPage : public QWidget
{
    Q_OBJECT
public:
    explicit HistoryPage(QWidget *parent = nullptr);

    void refresh();
    bool exportToCsv(const QString &filePath, QString *error = nullptr) const;
    int displayedRowCount() const;

    void setDefaultRange();

private slots:
    void onQueryClicked();
    void onResetClicked();
    void onExportClicked();
    void onAutoRefreshToggled(bool checked);

private:
    QString buildFilterSql() const;

    QComboBox *m_roomCombo = nullptr;
    QDateTimeEdit *m_startEdit = nullptr;
    QDateTimeEdit *m_endEdit = nullptr;
    QPushButton *m_queryButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QCheckBox *m_autoRefreshCheck = nullptr;
    QTimer *m_refreshTimer = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_feedbackLabel = nullptr;
    QTableView *m_table = nullptr;
    QSqlTableModel *m_model = nullptr;
};

#endif // HISTORYPAGE_H
