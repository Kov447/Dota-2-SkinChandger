#pragma once
#include <QMainWindow>
#include <QVector>

class QButtonGroup;
class QComboBox;
class QLabel;
class QStackedWidget;
class QToolButton;

namespace d2cm {
class AppContext;

/// Shell window: sidebar navigation, animated page stack and status bar.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(AppContext& ctx, QWidget* parent = nullptr);

    /// Page ids in navigation order.
    enum PageId { Dashboard, Cosmetics, Heroes, Weather, Terrain, Preview, Performance, Benchmark, Vpk, Compat,
                  Profiles, Settings, PageCount };

public Q_SLOTS:
    void navigate(int page);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    void build();
    void rebuild();          ///< recreates every widget (used after a language change)
    void updateStatusBar();
    void reloadProfileCombo();
    QWidget* createPage(int id);

    AppContext& m_ctx;
    QStackedWidget* m_stack = nullptr;
    QButtonGroup* m_nav = nullptr;
    QLabel* m_gameStatus = nullptr;
    QComboBox* m_profileCombo = nullptr;
    QVector<QWidget*> m_pages;
    int m_current = 0;
    bool m_updatingCombo = false;
};

} // namespace d2cm
