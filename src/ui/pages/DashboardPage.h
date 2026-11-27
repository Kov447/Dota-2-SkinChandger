#pragma once
#include "ui/widgets/Page.h"

class QGridLayout;
class QLabel;
class QVBoxLayout;

namespace d2cm {
class StatTile;

class DashboardPage : public Page {
    Q_OBJECT
public:
    explicit DashboardPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void refresh();
    StatTile *m_game, *m_version, *m_app, *m_profile, *m_mods, *m_warnings, *m_bench, *m_hw;
    QLabel* m_hwDetails;
    QLabel* m_installDetails;
};

} // namespace d2cm
