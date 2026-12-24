#include "thresholdpage.h"
#include "models/thresholdtablemodel.h"
#include "core/thresholdservice.h"
#include "protocol.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableView>
#include <QVBoxLayout>

ThresholdPage::ThresholdPage(ThresholdService *service, QWidget *parent)
    : QWidget(parent)
    , m_service(service)
{
    auto *rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(10);

    // ---------------- 左侧：编辑表单 ----------------
    auto *formGroup = new QGroupBox(QStringLiteral("编辑阈值"), this);
    formGroup->setFixedWidth(360);
    auto *formLayout = new QVBoxLayout(formGroup);
    formLayout->setContentsMargins(16, 16, 16, 14);
    formLayout->setSpacing(10);

    auto *fields = new QFormLayout;
    fields->setHorizontalSpacing(12);
    fields->setVerticalSpacing(10);

    m_roomCombo = new QComboBox(formGroup);
    const auto devices = Protocol::defaultDevices();
    for (const auto &device : devices) {
        m_roomCombo->addItem(device.name, device.id);
    }

    m_sensorCombo = new QComboBox(formGroup);
    const QStringList sensors = ThresholdService::sensors();
    for (const QString &sensor : sensors) {
        m_sensorCombo->addItem(QStringLiteral("%1（%2）")
                                   .arg(ThresholdService::sensorDisplayName(sensor),
                                        ThresholdService::sensorUnit(sensor)),
                               sensor);
    }

    m_lowSpin = new QDoubleSpinBox(formGroup);
    m_lowSpin->setDecimals(1);
    m_highSpin = new QDoubleSpinBox(formGroup);
    m_highSpin->setDecimals(1);
    m_lowSpin->setMinimumWidth(140);
    m_highSpin->setMinimumWidth(140);

    m_unitLabel = new QLabel(formGroup);
    m_unitLabel->setObjectName(QStringLiteral("hintLabel"));

    fields->addRow(QStringLiteral("房间节点"), m_roomCombo);
    fields->addRow(QStringLiteral("监测项"), m_sensorCombo);
    fields->addRow(QStringLiteral("下限"), m_lowSpin);
    fields->addRow(QStringLiteral("上限"), m_highSpin);
    fields->addRow(QStringLiteral("单位"), m_unitLabel);
    formLayout->addLayout(fields);

    m_currentLabel = new QLabel(formGroup);
    m_currentLabel->setObjectName(QStringLiteral("hintLabel"));
    m_currentLabel->setWordWrap(true);
    formLayout->addWidget(m_currentLabel);

    m_saveButton = new QPushButton(QStringLiteral("保存配置"), formGroup);
    m_saveButton->setObjectName(QStringLiteral("primaryButton"));
    formLayout->addWidget(m_saveButton);

    auto *ruleLabel = new QLabel(
        QStringLiteral("规则：下限必须小于上限；温度范围 -50~100 ℃，湿度 0~100 %，光照 0~200000 lx。"
                       "保存后立即作用于实时告警与自动调节。"),
        formGroup);
    ruleLabel->setObjectName(QStringLiteral("hintLabel"));
    ruleLabel->setWordWrap(true);
    formLayout->addWidget(ruleLabel);

    m_feedbackLabel = new QLabel(formGroup);
    m_feedbackLabel->setObjectName(QStringLiteral("feedbackLabel"));
    m_feedbackLabel->setWordWrap(true);
    formLayout->addWidget(m_feedbackLabel);
    formLayout->addStretch();

    // ---------------- 右侧：配置总览表格 ----------------
    auto *tableGroup = new QGroupBox(QStringLiteral("阈值配置总览（全部房间节点）"), this);
    auto *tableLayout = new QVBoxLayout(tableGroup);
    tableLayout->setContentsMargins(10, 14, 10, 10);
    tableLayout->setSpacing(6);

    m_model = new ThresholdTableModel(this);
    m_table = new QTableView(tableGroup);
    m_table->setObjectName(QStringLiteral("thresholdTable"));
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(36);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setHighlightSections(false);
    tableLayout->addWidget(m_table, 1);

    auto *tipLabel = new QLabel(QStringLiteral("提示：点击表格中的某一行，可将该房间与监测项的配置载入左侧表单进行修改。"), tableGroup);
    tipLabel->setObjectName(QStringLiteral("hintLabel"));
    tipLabel->setWordWrap(true);
    tableLayout->addWidget(tipLabel);

    rootLayout->addWidget(formGroup, 0);
    rootLayout->addWidget(tableGroup, 1);

    connect(m_roomCombo, &QComboBox::currentIndexChanged, this, &ThresholdPage::onRoomChanged);
    connect(m_sensorCombo, &QComboBox::currentIndexChanged, this, &ThresholdPage::onSensorChanged);
    connect(m_saveButton, &QPushButton::clicked, this, &ThresholdPage::onSaveClicked);
    connect(m_lowSpin, &QDoubleSpinBox::valueChanged, this, [this](double) { updateSaveState(); });
    connect(m_highSpin, &QDoubleSpinBox::valueChanged, this, [this](double) { updateSaveState(); });
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            &ThresholdPage::onTableRowActivated);
    connect(m_service, &ThresholdService::thresholdsChanged, this, &ThresholdPage::reload);

    reload();
}

void ThresholdPage::setAdmin(bool admin)
{
    m_admin = admin;
    m_lowSpin->setEnabled(admin);
    m_highSpin->setEnabled(admin);
    updateSaveState();
    if (!admin) {
        setFeedback(QStringLiteral("当前为访客模式，仅可查看阈值配置"), QStringLiteral("#6b7280"));
    } else if (m_feedbackLabel->text().startsWith(QStringLiteral("当前为访客"))) {
        m_feedbackLabel->clear();
    }
}

void ThresholdPage::updateSaveState()
{
    QString error;
    const bool valid = validateInputs(&error);
    if (m_admin) {
        m_saveButton->setEnabled(valid);
    } else {
        m_saveButton->setEnabled(false);
    }
    if (!valid) {
        setFeedback(error, QStringLiteral("#dc2626"));
        m_validationError = true;
    } else if (m_validationError) {
        m_feedbackLabel->clear();
        m_validationError = false;
    }
}

QString ThresholdPage::currentDeviceId() const
{
    return m_roomCombo->currentData().toString();
}

QString ThresholdPage::currentSensor() const
{
    return m_sensorCombo->currentData().toString();
}

void ThresholdPage::reload()
{
    if (!m_service) {
        return;
    }
    m_model->setRows(m_service->rows());
    loadFormFromCache();
}

void ThresholdPage::applySensorRanges(const QString &sensor)
{
    const QSignalBlocker lowBlocker(m_lowSpin);
    const QSignalBlocker highBlocker(m_highSpin);
    if (sensor == QLatin1String("temperature")) {
        m_lowSpin->setDecimals(1);
        m_highSpin->setDecimals(1);
        m_lowSpin->setRange(-50.0, 100.0);
        m_highSpin->setRange(-50.0, 100.0);
        m_lowSpin->setSingleStep(0.5);
        m_highSpin->setSingleStep(0.5);
    } else if (sensor == QLatin1String("humidity")) {
        m_lowSpin->setDecimals(1);
        m_highSpin->setDecimals(1);
        m_lowSpin->setRange(0.0, 100.0);
        m_highSpin->setRange(0.0, 100.0);
        m_lowSpin->setSingleStep(1.0);
        m_highSpin->setSingleStep(1.0);
    } else {
        m_lowSpin->setDecimals(0);
        m_highSpin->setDecimals(0);
        m_lowSpin->setRange(0.0, 200000.0);
        m_highSpin->setRange(0.0, 200000.0);
        m_lowSpin->setSingleStep(10.0);
        m_highSpin->setSingleStep(10.0);
    }
    m_unitLabel->setText(QStringLiteral("单位：%1").arg(ThresholdService::sensorUnit(sensor)));
}

void ThresholdPage::loadFormFromCache()
{
    if (!m_service) {
        return;
    }
    m_loading = true;
    const QString deviceId = currentDeviceId();
    const QString sensor = currentSensor();
    applySensorRanges(sensor);

    ThresholdRange range;
    if (m_service->range(deviceId, sensor, &range)) {
        const QSignalBlocker lowBlocker(m_lowSpin);
        const QSignalBlocker highBlocker(m_highSpin);
        m_lowSpin->setValue(range.low);
        m_highSpin->setValue(range.high);
        const bool isLight = sensor == QLatin1String("light");
        m_currentLabel->setText(
            QStringLiteral("当前配置：%1 · %2  %3 ~ %4 %5")
                .arg(Protocol::deviceName(deviceId), ThresholdService::sensorDisplayName(sensor))
                .arg(range.low, 0, 'f', isLight ? 0 : 1)
                .arg(range.high, 0, 'f', isLight ? 0 : 1)
                .arg(ThresholdService::sensorUnit(sensor)));
    } else {
        m_currentLabel->setText(QStringLiteral("当前配置：尚未配置阈值"));
    }
    m_loading = false;
    updateSaveState();
}

void ThresholdPage::onRoomChanged()
{
    if (m_loading) {
        return;
    }
    loadFormFromCache();
}

void ThresholdPage::onSensorChanged()
{
    if (m_loading) {
        return;
    }
    applySensorRanges(currentSensor());
    loadFormFromCache();
}

void ThresholdPage::onTableRowActivated(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED(previous)
    if (m_loading || !current.isValid()) {
        return;
    }
    const ThresholdRow *row = m_model->rowAt(current.row());
    if (!row) {
        return;
    }
    m_loading = true;
    m_roomCombo->setCurrentIndex(m_roomCombo->findData(row->deviceId));
    m_sensorCombo->setCurrentIndex(m_sensorCombo->findData(row->sensor));
    m_loading = false;
    loadFormFromCache();
}

bool ThresholdPage::validateInputs(QString *error) const
{
    const QString sensor = currentSensor();
    const double low = m_lowSpin->value();
    const double high = m_highSpin->value();
    if (low >= high) {
        if (error) {
            *error = QStringLiteral("下限必须小于上限，请修改后重试");
        }
        return false;
    }
    if (sensor == QLatin1String("temperature")) {
        if (low < -50.0 || high > 100.0) {
            if (error) {
                *error = QStringLiteral("温度阈值应在 -50 ~ 100 ℃ 范围内");
            }
            return false;
        }
    } else if (sensor == QLatin1String("humidity")) {
        if (low < 0.0 || high > 100.0) {
            if (error) {
                *error = QStringLiteral("湿度阈值应在 0 ~ 100 % 范围内");
            }
            return false;
        }
    } else if (sensor == QLatin1String("light")) {
        if (low < 0.0 || high > 200000.0) {
            if (error) {
                *error = QStringLiteral("光照阈值应在 0 ~ 200000 lx 范围内");
            }
            return false;
        }
    }
    return true;
}

void ThresholdPage::onSaveClicked()
{
    if (!m_admin) {
        setFeedback(QStringLiteral("当前为访客模式，无修改权限"), QStringLiteral("#dc2626"));
        return;
    }
    QString error;
    if (!validateInputs(&error)) {
        setFeedback(error, QStringLiteral("#dc2626"));
        return;
    }
    const QString deviceId = currentDeviceId();
    const QString sensor = currentSensor();
    if (!m_service->save(deviceId, sensor, m_lowSpin->value(), m_highSpin->value(), &error)) {
        setFeedback(QStringLiteral("保存失败：%1").arg(error), QStringLiteral("#dc2626"));
        return;
    }
    setFeedback(QStringLiteral("已保存：%1 · %2，告警判断与自动调节立即生效")
                    .arg(Protocol::deviceName(deviceId), ThresholdService::sensorDisplayName(sensor)),
                QStringLiteral("#15803d"));
}

void ThresholdPage::setFeedback(const QString &text, const QString &color)
{
    m_feedbackLabel->setText(text);
    m_feedbackLabel->setStyleSheet(QStringLiteral("color:%1; font-weight:600;").arg(color));
}
