#pragma once
#include "ui/widgets/Page.h"

#include <memory>

class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSortFilterProxyModel;
class QTableView;

namespace d2cm {
class VpkArchive;
class VpkEntryModel;

/// VPK browser: open archives read-only, search, extract, verify integrity,
/// and build a new single-file VPK from a folder.
class VpkPage : public Page {
    Q_OBJECT
public:
    explicit VpkPage(AppContext& ctx, QWidget* parent = nullptr);
    ~VpkPage() override;

private:
    void openArchive(const QString& path);
    void extractSelected();
    void verify();
    void buildFromFolder();
    void applyFilter();

    std::shared_ptr<VpkArchive> m_vpk;
    VpkEntryModel* m_model;
    QSortFilterProxyModel* m_proxy;
    QTableView* m_view;
    QLineEdit* m_filter;
    QComboBox* m_ext;
    QLabel* m_info;
    QLabel* m_result;
    QProgressBar* m_progress;
    QPushButton* m_verifyBtn;
    std::shared_ptr<std::atomic_bool> m_cancel;
};

} // namespace d2cm
