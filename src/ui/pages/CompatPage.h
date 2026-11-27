#pragma once
#include "compat/CompatibilityEngine.h"
#include "ui/widgets/Page.h"

#include <QHash>

class QComboBox;
class QLabel;
class QTreeWidget;

namespace d2cm {
class StatTile;

class CompatPage : public Page {
    Q_OBJECT
public:
    explicit CompatPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void run();
    void exportReport();
    void verifyFiles();

    QComboBox* m_scope;
    QHash<int, StatTile*> m_tiles;
    QTreeWidget* m_tree;
    QLabel* m_gameIndex;
    CompatReport m_report;
};

} // namespace d2cm
