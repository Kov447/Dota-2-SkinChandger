#pragma once
#include "ui/widgets/Page.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QTableWidget;

namespace d2cm {

class ProfilesPage : public Page {
    Q_OBJECT
public:
    explicit ProfilesPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void reloadProfiles();
    void showProfile();
    void saveDetails();
    void moveMod(int delta);
    void reloadBackups();
    int selectedProfileId() const;
    int selectedBackupId() const;

    QListWidget* m_list;
    QLabel* m_header;
    QComboBox* m_opt;
    QLineEdit* m_launch;
    QPlainTextEdit* m_notes;
    QListWidget* m_mods;
    QTableWidget* m_backups;
    bool m_loading = false;
};

} // namespace d2cm
