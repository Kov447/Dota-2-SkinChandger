#pragma once
#include "ui/widgets/Page.h"

class QLabel;
class QLineEdit;
class QListWidget;
class QVBoxLayout;

namespace d2cm {

/// Per-hero view: hero list from the game data, the hero's mods grouped by
/// category, and saved cosmetic combinations (stored in the active profile).
class HeroesPage : public Page {
    Q_OBJECT
public:
    explicit HeroesPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void reloadHeroes();
    void showHero(const QString& shortName);
    void saveCombination();
    QListWidget* m_list;
    QLineEdit* m_search;
    QVBoxLayout* m_detail;
    QLabel* m_source;
    QString m_current;
};

} // namespace d2cm
