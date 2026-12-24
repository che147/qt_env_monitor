#ifndef THRESHOLDPAGE_H
#define THRESHOLDPAGE_H

#include <QWidget>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTableView;
class ThresholdService;
class ThresholdTableModel;

// 阈值配置页：左侧编辑三房间 × 三传感器的上下限，右侧 Model/View 表格总览全部配置。
class ThresholdPage : public QWidget
{
    Q_OBJECT
public:
    explicit ThresholdPage(ThresholdService *service, QWidget *parent = nullptr);

    void setAdmin(bool admin);
    void reload();

private slots:
    void onRoomChanged();
    void onSensorChanged();
    void onSaveClicked();
    void onTableRowActivated(const QModelIndex &current, const QModelIndex &previous);

private:
    QString currentDeviceId() const;
    QString currentSensor() const;
    void loadFormFromCache();
    void applySensorRanges(const QString &sensor);
    void updateSaveState();
    void setFeedback(const QString &text, const QString &color);
    bool validateInputs(QString *error) const;

    ThresholdService *m_service = nullptr;
    ThresholdTableModel *m_model = nullptr;
    QTableView *m_table = nullptr;
    QComboBox *m_roomCombo = nullptr;
    QComboBox *m_sensorCombo = nullptr;
    QDoubleSpinBox *m_lowSpin = nullptr;
    QDoubleSpinBox *m_highSpin = nullptr;
    QLabel *m_unitLabel = nullptr;
    QLabel *m_currentLabel = nullptr;
    QLabel *m_feedbackLabel = nullptr;
    QPushButton *m_saveButton = nullptr;
    bool m_admin = false;
    bool m_loading = false;
    bool m_validationError = false;
};

#endif // THRESHOLDPAGE_H
