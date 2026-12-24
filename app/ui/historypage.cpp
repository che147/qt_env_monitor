#include "historypage.h"
#include "core/database.h"
#include "protocol.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QTableView>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

namespace {

// 在 SQL 表模型的基础上把 device_id 显示为中文房间名
class HistorySqlModel : public QSqlTableModel
{
public:
    using QSqlTableModel::QSqlTableModel;

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override
    {
        if (role == Qt::DisplayRole && index.column() == 2) {
            const QString deviceId = QSqlTableModel::data(index, Qt::DisplayRole).toString();
            return Protocol::deviceName(deviceId);
        }
        if (role == Qt::TextAlignmentRole) {
            return QVariant(Qt::AlignCenter);
        }
        return QSqlTableModel::data(index, role);
    }
};

} // namespace

HistoryPage::HistoryPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(10);

    auto *filterGroup = new QGroupBox(QStringLiteral("查询条件"), this);
    auto *filterLayout = new QHBoxLayout(filterGroup);
    filterLayout->setContentsMargins(14, 14, 14, 12);
    filterLayout->setSpacing(10);

    m_roomCombo = new QComboBox(filterGroup);
    m_roomCombo->addItem(QStringLiteral("全部房间"), QStringLiteral("all"));
    const auto devices = Protocol::defaultDevices();
    for (const auto &device : devices) {
        m_roomCombo->addItem(device.name, device.id);
    }

    m_startEdit = new QDateTimeEdit(filterGroup);
    m_startEdit->setCalendarPopup(true);
    m_startEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_endEdit = new QDateTimeEdit(filterGroup);
    m_endEdit->setCalendarPopup(true);
    m_endEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    setDefaultRange();
    connect(m_endEdit, &QDateTimeEdit::dateTimeChanged, this, &HistoryPage::onEndTimeEdited);

    m_queryButton = new QPushButton(QStringLiteral("查询"), filterGroup);
    m_queryButton->setObjectName(QStringLiteral("primaryButton"));
    m_queryButton->setDefault(true);
    m_resetButton = new QPushButton(QStringLiteral("重置"), filterGroup);
    m_exportButton = new QPushButton(QStringLiteral("导出 CSV"), filterGroup);
    m_autoRefreshCheck = new QCheckBox(QStringLiteral("每 3 秒自动刷新"), filterGroup);
    m_autoRefreshCheck->setChecked(true);

    filterLayout->addWidget(new QLabel(QStringLiteral("房间"), filterGroup));
    filterLayout->addWidget(m_roomCombo);
    filterLayout->addSpacing(6);
    filterLayout->addWidget(new QLabel(QStringLiteral("开始时间"), filterGroup));
    filterLayout->addWidget(m_startEdit);
    filterLayout->addWidget(new QLabel(QStringLiteral("结束时间"), filterGroup));
    filterLayout->addWidget(m_endEdit);
    filterLayout->addStretch();
    filterLayout->addWidget(m_autoRefreshCheck);
    filterLayout->addWidget(m_queryButton);
    filterLayout->addWidget(m_resetButton);
    filterLayout->addWidget(m_exportButton);
    rootLayout->addWidget(filterGroup);

    m_model = new HistorySqlModel(this, QSqlDatabase::database(Database::mainConnectionName()));
    m_model->setTable(QStringLiteral("telemetry"));
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("采集时间"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("房间节点"));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("温度(℃)"));
    m_model->setHeaderData(4, Qt::Horizontal, QStringLiteral("湿度(%)"));
    m_model->setHeaderData(5, Qt::Horizontal, QStringLiteral("光照(lx)"));
    m_model->setSort(1, Qt::DescendingOrder);

    m_table = new QTableView(this);
    m_table->setObjectName(QStringLiteral("historyTable"));
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(1, Qt::DescendingOrder);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(30);
    m_table->setColumnHidden(0, true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(1, 190);
    m_table->setColumnWidth(2, 120);
    m_table->setColumnWidth(3, 110);
    m_table->setColumnWidth(4, 110);
    m_table->setColumnWidth(5, 110);
    m_table->horizontalHeader()->setHighlightSections(false);
    rootLayout->addWidget(m_table, 1);

    auto *footerLayout = new QHBoxLayout;
    m_countLabel = new QLabel(this);
    m_feedbackLabel = new QLabel(this);
    m_feedbackLabel->setObjectName(QStringLiteral("feedbackLabel"));
    footerLayout->addWidget(m_countLabel);
    footerLayout->addSpacing(16);
    footerLayout->addWidget(m_feedbackLabel, 1);
    rootLayout->addLayout(footerLayout);

    connect(m_queryButton, &QPushButton::clicked, this, &HistoryPage::onQueryClicked);
    connect(m_resetButton, &QPushButton::clicked, this, &HistoryPage::onResetClicked);
    connect(m_exportButton, &QPushButton::clicked, this, &HistoryPage::onExportClicked);
    connect(m_autoRefreshCheck, &QCheckBox::toggled, this, &HistoryPage::onAutoRefreshToggled);

    // 页面可见时定期按当前筛选条件刷新，便于观察新入库的遥测记录
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(3000);
    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        if (isVisible() && m_autoRefreshCheck->isChecked()) {
            refresh();
        }
    });
    m_refreshTimer->start();

    refresh();
}

void HistoryPage::onAutoRefreshToggled(bool checked)
{
    m_feedbackLabel->setText(checked ? QStringLiteral("自动刷新已开启（每 3 秒）")
                                     : QStringLiteral("自动刷新已关闭，可手动点击“查询”"));
    m_feedbackLabel->setStyleSheet(QStringLiteral("color:#6b7280;"));
    if (checked && isVisible()) {
        refresh();
    }
}

void HistoryPage::setDefaultRange()
{
    const QDateTime now = QDateTime::currentDateTime();
    {
        const QSignalBlocker startBlocker(m_startEdit);
        const QSignalBlocker endBlocker(m_endEdit);
        m_startEdit->setDateTime(now.addSecs(-24 * 3600));
        m_endEdit->setDateTime(now.addSecs(60));
    }
    m_followNow = true;
}

void HistoryPage::onEndTimeEdited()
{
    // 用户手动修改结束时间后不再自动跟随当前时间
    m_followNow = false;
}

QString HistoryPage::buildFilterSql() const
{
    QStringList conditions;
    conditions << QStringLiteral("1 = 1");
    const QString room = m_roomCombo->currentData().toString();
    if (room != QLatin1String("all") && !room.isEmpty()) {
        conditions << QStringLiteral("device_id = '%1'").arg(room);
    }
    conditions << QStringLiteral("ts >= '%1'")
                      .arg(m_startEdit->dateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")))
               << QStringLiteral("ts <= '%1'")
                      .arg(m_endEdit->dateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    return conditions.join(QStringLiteral(" AND "));
}

void HistoryPage::refresh()
{
    if (!m_model) {
        return;
    }
    if (m_followNow) {
        const QSignalBlocker blocker(m_endEdit);
        m_endEdit->setDateTime(QDateTime::currentDateTime().addSecs(60));
    }
    m_model->setFilter(buildFilterSql());
    const bool ok = m_model->select();
    if (!ok) {
        m_countLabel->setText(QStringLiteral("查询失败"));
        m_feedbackLabel->setText(m_model->lastError().text());
        m_feedbackLabel->setStyleSheet(QStringLiteral("color:#dc2626;"));
        return;
    }
    const int count = m_model->rowCount();
    m_countLabel->setText(QStringLiteral("共查询到 %1 条历史记录").arg(count));
    if (m_feedbackLabel->styleSheet().contains(QStringLiteral("#dc2626"))) {
        m_feedbackLabel->clear();
        m_feedbackLabel->setStyleSheet(QString());
    }
}

int HistoryPage::displayedRowCount() const
{
    return m_model ? m_model->rowCount() : 0;
}

void HistoryPage::onQueryClicked()
{
    if (m_startEdit->dateTime() > m_endEdit->dateTime()) {
        m_feedbackLabel->setText(QStringLiteral("开始时间不能晚于结束时间，请调整后重试"));
        m_feedbackLabel->setStyleSheet(QStringLiteral("color:#dc2626;"));
        return;
    }
    refresh();
    m_feedbackLabel->setText(QStringLiteral("查询完成"));
    m_feedbackLabel->setStyleSheet(QStringLiteral("color:#15803d;"));
}

void HistoryPage::onResetClicked()
{
    m_roomCombo->setCurrentIndex(0);
    setDefaultRange();
    refresh();
    m_feedbackLabel->setText(QStringLiteral("已恢复默认条件（全部房间 · 最近 24 小时）"));
    m_feedbackLabel->setStyleSheet(QStringLiteral("color:#6b7280;"));
}

bool HistoryPage::exportToCsv(const QString &filePath, QString *error) const
{
    if (!m_model) {
        if (error) {
            *error = QStringLiteral("查询模型未初始化");
        }
        return false;
    }
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = QStringLiteral("无法写入文件：%1").arg(file.errorString());
        }
        return false;
    }
    file.write("\xEF\xBB\xBF"); // UTF-8 BOM，便于 Excel 正确识别中文
    QTextStream stream(&file);
    stream << QStringLiteral("采集时间,房间节点,温度(℃),湿度(%),光照(lx)\n");
    for (int row = 0; row < m_model->rowCount(); ++row) {
        const QSqlRecord record = m_model->record(row);
        const QString time = record.value(1).toString();
        const QString room = Protocol::deviceName(record.value(2).toString());
        const QString temperature = QString::number(record.value(3).toDouble(), 'f', 1);
        const QString humidity = QString::number(record.value(4).toDouble(), 'f', 1);
        const QString light = QString::number(record.value(5).toDouble(), 'f', 0);
        stream << time << ',' << room << ',' << temperature << ',' << humidity << ',' << light << '\n';
    }
    stream.flush();
    file.close();
    return true;
}

void HistoryPage::onExportClicked()
{
    const QString defaultName =
        QStringLiteral("history_%1.csv").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出历史数据"),
                                                QDir::home().filePath(defaultName),
                                                QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty()) {
        return;
    }
    if (!path.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".csv");
    }
    QString error;
    if (exportToCsv(path, &error)) {
        m_feedbackLabel->setText(QStringLiteral("已导出 %1 条记录到 %2").arg(displayedRowCount()).arg(path));
        m_feedbackLabel->setStyleSheet(QStringLiteral("color:#15803d;"));
    } else {
        m_feedbackLabel->setText(QStringLiteral("导出失败：%1").arg(error));
        m_feedbackLabel->setStyleSheet(QStringLiteral("color:#dc2626;"));
        QMessageBox::warning(this, QStringLiteral("导出失败"), error);
    }
}
