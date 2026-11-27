#pragma once
#include "ui/widgets/Page.h"

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;
class QTimer;

namespace d2cm {
class LineChart;

class PerformancePage : public Page {
    Q_OBJECT
public:
    explicit PerformancePage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

protected:
    void hideEvent(QHideEvent* e) override;

private:
    void refreshHardware();
    void refreshPreview();
    void refreshProcesses();
    void refreshVideo();
    void apply();
    QString selectedProfile() const;

    QLabel* m_hw;
    QLabel* m_recommend;
    LineChart* m_chart;
    QTableWidget* m_procs;
    QButtonGroup* m_profiles;
    QLabel* m_profileSummary;
    QTableWidget* m_changes;
    QComboBox* m_resolution;
    QLineEdit* m_launch;
    QTableWidget* m_video;
    QLabel* m_status;
    QTimer* m_procTimer;
};

} // namespace d2cm
