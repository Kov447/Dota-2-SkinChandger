#pragma once
#include "update/UpdateManager.h"
#include "ui/widgets/Page.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

namespace d2cm {

class SettingsPage : public Page {
    Q_OBJECT
public:
    explicit SettingsPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void reloadDownloads();
    QComboBox* m_lang;
    QLineEdit* m_dota;
    QLabel* m_dotaStatus;
    QLineEdit* m_presentMon;
    QLineEdit* m_manifest;
    QCheckBox* m_checkOnStart;
    QCheckBox* m_anim;
    QLabel* m_updateStatus;
    QPlainTextEdit* m_changelog;
    QPushButton* m_download;
    QProgressBar* m_progress;
    QListWidget* m_downloads;
    QListWidget* m_modUpdates;
    ReleaseInfo m_latest;
    QVector<ModUpdate> m_pendingMods;
};

} // namespace d2cm
