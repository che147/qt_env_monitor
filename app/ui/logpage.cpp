#include "logpage.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QVBoxLayout>

LogPage::LogPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(8);

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(8);

    auto *filterLabel = new QLabel(QStringLiteral("方向过滤"), this);
    m_filterCombo = new QComboBox(this);
    m_filterCombo->addItem(QStringLiteral("全部"), QStringLiteral("all"));
    m_filterCombo->addItem(QStringLiteral("上行（设备 → Qt）"), QStringLiteral("上行"));
    m_filterCombo->addItem(QStringLiteral("下行（Qt → 设备）"), QStringLiteral("下行"));
    m_filterCombo->addItem(QStringLiteral("系统"), QStringLiteral("系统"));
    m_filterCombo->setMinimumWidth(180);

    m_clearButton = new QPushButton(QStringLiteral("清空日志"), this);
    m_clearButton->setObjectName(QStringLiteral("dangerButton"));

    toolbar->addWidget(filterLabel);
    toolbar->addWidget(m_filterCombo);
    toolbar->addStretch();
    toolbar->addWidget(m_clearButton);
    rootLayout->addLayout(toolbar);

    m_model = new LogModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterKeyColumn(LogModel::DirectionColumn);
    m_proxy->setDynamicSortFilter(true);

    m_table = new QTableView(this);
    m_table->setObjectName(QStringLiteral("logTable"));
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(30);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->setColumnWidth(LogModel::TimeColumn, 80);
    m_table->setColumnWidth(LogModel::DirectionColumn, 60);
    m_table->setColumnWidth(LogModel::DeviceColumn, 170);
    m_table->setColumnWidth(LogModel::TypeColumn, 120);
    m_table->setColumnWidth(LogModel::SummaryColumn, 440);
    m_table->setColumnWidth(LogModel::RawColumn, 420);
    rootLayout->addWidget(m_table, 1);

    auto *footer = new QHBoxLayout;
    m_countLabel = new QLabel(this);
    auto *hint = new QLabel(
        QStringLiteral("上行：设备上报的 hello / 遥测 / 心跳 / 应答；下行：Qt 下发的控制命令与重发；系统：连接、解析、超时、离线与告警事件。"),
        this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    footer->addWidget(m_countLabel);
    footer->addSpacing(16);
    footer->addWidget(hint, 1);
    rootLayout->addLayout(footer);

    connect(m_filterCombo, &QComboBox::currentIndexChanged, this, &LogPage::onFilterChanged);
    connect(m_clearButton, &QPushButton::clicked, this, &LogPage::onClearClicked);

    updateCount();
}

LogModel *LogPage::logModel() const
{
    return m_model;
}

void LogPage::appendLog(const LogRow &row)
{
    m_model->appendRow(row);
    updateCount();
    const int rows = m_proxy->rowCount();
    if (rows > 0) {
        m_table->scrollTo(m_proxy->index(rows - 1, 0));
    }
}

void LogPage::clearLogs()
{
    m_model->clear();
    updateCount();
}

int LogPage::totalCount() const
{
    return m_model->rowCount();
}

int LogPage::visibleCount() const
{
    return m_proxy->rowCount();
}

void LogPage::onFilterChanged(int index)
{
    Q_UNUSED(index)
    const QString value = m_filterCombo->currentData().toString();
    if (value == QLatin1String("all")) {
        m_proxy->setFilterFixedString(QString());
    } else {
        m_proxy->setFilterFixedString(value);
    }
    updateCount();
}

void LogPage::onClearClicked()
{
    clearLogs();
}

void LogPage::updateCount()
{
    m_countLabel->setText(QStringLiteral("共 %1 条 · 当前显示 %2 条")
                              .arg(m_model->rowCount())
                              .arg(m_proxy->rowCount()));
}
