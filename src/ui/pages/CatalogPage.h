#pragma once
#include "ui/widgets/Page.h"

#include <QStringList>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;

namespace d2cm {
class FlowLayout;

/// Browsable mod catalog. The same page serves Cosmetics (all categories),
/// Weather and Terrain (pre-filtered category sets).
class CatalogPage : public Page {
    Q_OBJECT
public:
    enum class Mode { All, Weather, Terrain };
    CatalogPage(AppContext& ctx, Mode mode, QWidget* parent = nullptr);
    void onShown() override;

private:
    void rebuildGrid();
    void importFolder();
    void importVpk();
    void buildVpk();
    void openDetails(const QString& id);
    QStringList allowedCategories() const;

    Mode m_mode;
    QLineEdit* m_search;
    QComboBox* m_category;
    QComboBox* m_sort;
    QButtonGroup* m_filter;
    FlowLayout* m_flow;
    QLabel* m_empty;
    QLabel* m_count;
    bool m_dirty = true;
};

} // namespace d2cm
