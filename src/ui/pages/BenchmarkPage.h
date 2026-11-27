#pragma once
#include "ui/widgets/Page.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;

namespace d2cm {
class LineChart;
class StatTile;

class BenchmarkPage : public Page {
    Q_OBJECT
public:
    explicit BenchmarkPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void reload();
    void showRun(int id);
    void updateComparison();
    void startCapture();
    void importCsv();

    QLabel* m_pmStatus;
    QSpinBox* m_seconds;
    QLineEdit* m_label;
    QPushButton* m_start;
    QPushButton* m_cancel;
    QLabel* m_captureStatus;
    QTimer* m_countdown;
    int m_remaining = 0;

    StatTile *m_avg, *m_p1, *m_p01, *m_min, *m_ft, *m_sd;
    LineChart* m_frameChart;
    LineChart* m_history;
    QTableWidget* m_table;
    QComboBox* m_base;
    QComboBox* m_cmp;
    QTableWidget* m_compare;
    QLabel* m_verdict;
};

} // namespace d2cm
