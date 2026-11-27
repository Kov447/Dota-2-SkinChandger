#include "SettingsPage.h"
#include "core/AppPaths.h"
#include "core/I18n.h"
#include "core/Logger.h"
#include "ui/AppContext.h"
#include "ui/widgets/Card.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace d2cm {

SettingsPage::SettingsPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Settings"), T("Language, game location, tools, updates and data."));
    SettingsStore& s = m_ctx.settings();

    // General
    auto* gen = new Card(T("General"), this);
    auto* gf = new QFormLayout();
    gf->setSpacing(12);
    m_lang = new QComboBox(gen);
    for (const auto& lang : I18n::instance().available()) {
        m_lang->addItem(lang.nativeName, lang.code);
        if (lang.code == I18n::instance().language()) m_lang->setCurrentIndex(m_lang->count() - 1);
    }
    connect(m_lang, &QComboBox::activated, this, [this](int i) {
        const QString code = m_lang->itemData(i).toString();
        m_ctx.settings().setValue(SettingsStore::kLanguage, code);
        I18n::instance().setLanguage(code);   // the main window rebuilds itself
    });
    gf->addRow(T("Interface language"), m_lang);
    m_anim = new QCheckBox(T("Smooth page transitions"), gen);
    m_anim->setChecked(s.boolean(SettingsStore::kAnimations, true));
    connect(m_anim, &QCheckBox::toggled, this, [this](bool on) { m_ctx.settings().setValue(SettingsStore::kAnimations, on); });
    gf->addRow(T("Animations"), m_anim);
    gen->body()->addLayout(gf);
    l->addWidget(gen);

    // Game
    auto* game = new Card(T("Dota 2"), this);
    auto* dr = new QHBoxLayout();
    m_dota = new QLineEdit(s.string(SettingsStore::kDotaPathOverride), game);
    m_dota->setPlaceholderText(T("Automatic (Steam libraries)"));
    dr->addWidget(m_dota, 1);
    auto* browse = new QPushButton(T("Browse…"), game);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, T("Select the \"dota 2 beta\" folder"));
        if (d.isEmpty()) return;
        m_dota->setText(d);
        m_ctx.settings().setValue(SettingsStore::kDotaPathOverride, d);
    });
    dr->addWidget(browse);
    auto* autoBtn = new QPushButton(T("Auto-detect"), game);
    connect(autoBtn, &QPushButton::clicked, this, [this] {
        m_dota->clear();
        m_ctx.settings().setValue(SettingsStore::kDotaPathOverride, QString());
    });
    dr->addWidget(autoBtn);
    game->body()->addLayout(dr);
    m_dotaStatus = Ui::hint(QString(), game);
    game->body()->addWidget(m_dotaStatus);
    connect(&m_ctx, &AppContext::installChanged, this, &SettingsPage::onShown);
    l->addWidget(game);

    // Tools
    auto* tools = new Card(T("Benchmark tool"), this);
    auto* tr = new QHBoxLayout();
    m_presentMon = new QLineEdit(s.string(SettingsStore::kPresentMonPath), tools);
    m_presentMon->setPlaceholderText(T("Path to PresentMon.exe"));
    connect(m_presentMon, &QLineEdit::editingFinished, this, [this] {
        m_ctx.settings().setValue(SettingsStore::kPresentMonPath, m_presentMon->text().trimmed());
    });
    tr->addWidget(m_presentMon, 1);
    auto* pmb = new QPushButton(T("Browse…"), tools);
    connect(pmb, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, T("Select PresentMon executable"), QString(), T("Programs (*.exe);;All files (*)"));
        if (f.isEmpty()) return;
        m_presentMon->setText(f);
        m_ctx.settings().setValue(SettingsStore::kPresentMonPath, f);
    });
    tr->addWidget(pmb);
    tools->body()->addLayout(tr);
    tools->body()->addWidget(Ui::hint(T("PresentMon is free and open source (github.com/GameTechDev/PresentMon). It measures frame "
                                        "times through Windows event tracing without touching the game process."), tools));
    l->addWidget(tools);

    // Updates
    auto* upd = new Card(T("Updates"), this);
    auto* uf = new QFormLayout();
    m_manifest = new QLineEdit(s.string(SettingsStore::kUpdateManifestUrl), upd);
    m_manifest->setPlaceholderText(QStringLiteral("https://…/d2cm-update.json"));
    connect(m_manifest, &QLineEdit::editingFinished, this, [this] {
        m_ctx.settings().setValue(SettingsStore::kUpdateManifestUrl, m_manifest->text().trimmed());
    });
    uf->addRow(T("Update source (HTTPS)"), m_manifest);
    m_checkOnStart = new QCheckBox(T("Check for updates when the app starts"), upd);
    m_checkOnStart->setChecked(s.boolean(SettingsStore::kCheckUpdatesOnStart, false));
    connect(m_checkOnStart, &QCheckBox::toggled, this, [this](bool on) { m_ctx.settings().setValue(SettingsStore::kCheckUpdatesOnStart, on); });
    uf->addRow(QString(), m_checkOnStart);
    upd->body()->addLayout(uf);
    auto* ur = new QHBoxLayout();
    auto* check = Ui::primary(T("Check for app update"), upd);
    connect(check, &QPushButton::clicked, this, [this] {
        m_ctx.settings().setValue(SettingsStore::kUpdateManifestUrl, m_manifest->text().trimmed());
        m_updateStatus->setText(T("Checking…"));
        m_ctx.updates().checkForAppUpdate(QStringLiteral(D2CM_VERSION));
    });
    ur->addWidget(check);
    m_download = new QPushButton(T("Download & verify"), upd);
    m_download->setEnabled(false);
    connect(m_download, &QPushButton::clicked, this, [this] {
        m_progress->show();
        m_updateStatus->setText(T("Downloading…"));
        m_ctx.updates().downloadRelease(m_latest);
    });
    ur->addWidget(m_download);
    auto* modCheck = new QPushButton(T("Check mod updates"), upd);
    connect(modCheck, &QPushButton::clicked, this, [this] {
        m_updateStatus->setText(T("Checking mod updates…"));
        m_ctx.updates().checkModUpdates(m_ctx.library());
    });
    ur->addWidget(modCheck);
    ur->addStretch();
    upd->body()->addLayout(ur);
    m_progress = new QProgressBar(upd);
    m_progress->hide();
    upd->body()->addWidget(m_progress);
    m_updateStatus = Ui::muted(T("Updates are never installed automatically. Every download is checked against its "
                                 "published SHA-256 before you can run it."), upd);
    upd->body()->addWidget(m_updateStatus);
    m_changelog = new QPlainTextEdit(upd);
    m_changelog->setReadOnly(true);
    m_changelog->setPlaceholderText(T("Changelog"));
    m_changelog->setMaximumHeight(140);
    upd->body()->addWidget(m_changelog);
    upd->body()->addWidget(Ui::sectionTitle(T("Mod updates"), upd));
    m_modUpdates = new QListWidget(upd);
    m_modUpdates->setMaximumHeight(140);
    upd->body()->addWidget(m_modUpdates);
    auto* installMod = new QPushButton(T("Install selected mod update"), upd);
    connect(installMod, &QPushButton::clicked, this, [this] {
        const int r = m_modUpdates->currentRow();
        if (r < 0 || r >= m_pendingMods.size()) return;
        m_progress->show();
        m_ctx.updates().installModUpdate(m_ctx.library(), m_pendingMods[r]);
    });
    upd->body()->addWidget(installMod);
    upd->body()->addWidget(Ui::hint(T("A mod update is added as a new version; the previous version stays in the library so "
                                      "you can switch back from the mod's page."), upd));
    upd->body()->addWidget(Ui::sectionTitle(T("Downloaded app versions (rollback)"), upd));
    m_downloads = new QListWidget(upd);
    m_downloads->setMaximumHeight(120);
    upd->body()->addWidget(m_downloads);
    auto* runInst = new QPushButton(T("Open selected installer"), upd);
    connect(runInst, &QPushButton::clicked, this, [this] {
        auto* it = m_downloads->currentItem();
        if (!it) return;
        const QString file = it->data(Qt::UserRole).toString();
        if (QMessageBox::question(this, T("Run installer"),
                                  T("Open %1? Its checksum was verified. Close the app before installing.").arg(QFileInfo(file).fileName())) ==
            QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl::fromLocalFile(file));
    });
    upd->body()->addWidget(runInst);
    l->addWidget(upd);

    UpdateManager& um = m_ctx.updates();
    connect(&um, &UpdateManager::appUpdateAvailable, this, [this](const ReleaseInfo& r, const QVector<ReleaseInfo>&) {
        m_latest = r;
        m_download->setEnabled(true);
        m_updateStatus->setText(T("Version %1 is available (you have %2).").arg(r.version, QStringLiteral(D2CM_VERSION)));
        m_changelog->setPlainText(r.changelog);
    });
    connect(&um, &UpdateManager::appUpToDate, this, [this](const QVector<ReleaseInfo>&) {
        m_download->setEnabled(false);
        m_updateStatus->setText(T("You have the latest version (%1).").arg(QStringLiteral(D2CM_VERSION)));
    });
    connect(&um, &UpdateManager::downloadProgress, this, [this](qint64 rec, qint64 total) {
        m_progress->setRange(0, total > 0 ? int(total / 1024) : 0);
        m_progress->setValue(int(rec / 1024));
    });
    connect(&um, &UpdateManager::downloadFinished, this, [this](const QString& file, const QString& version) {
        m_progress->hide();
        m_updateStatus->setText(T("Version %1 downloaded and verified: %2").arg(version, file));
        reloadDownloads();
    });
    connect(&um, &UpdateManager::modUpdatesFound, this, [this](const QVector<ModUpdate>& ups) {
        m_pendingMods = ups;
        m_modUpdates->clear();
        for (const ModUpdate& u : ups) {
            const auto rec = m_ctx.library().get(u.modId);
            m_modUpdates->addItem(T("%1: %2 → %3").arg(rec ? rec->manifest.name : u.modId, u.currentVersion, u.release.version));
        }
        m_updateStatus->setText(ups.isEmpty() ? T("All mods with an update source are up to date.")
                                              : T("%1 mod update(s) available.").arg(ups.size()));
    });
    connect(&um, &UpdateManager::modUpdateInstalled, this, [this](const QString& id, const QString& v) {
        m_progress->hide();
        m_updateStatus->setText(T("%1 updated to %2. The old version is kept for rollback.").arg(id, v));
        m_ctx.updates().checkModUpdates(m_ctx.library());
    });
    connect(&um, &UpdateManager::failed, this, [this](const QString& e) {
        m_progress->hide();
        m_updateStatus->setText(QStringLiteral("<span style='color:#f43f5e'>%1</span>").arg(e.toHtmlEscaped()));
    });

    // Data
    auto* data = new Card(T("Data & privacy"), this);
    data->body()->addWidget(Ui::muted(T("Everything is stored locally in %1. The app sends no telemetry; network access is used "
                                        "only for update checks you configure.").arg(AppPaths::root()), data));
    auto* drr = new QHBoxLayout();
    auto* openData = new QPushButton(T("Open data folder"), data);
    connect(openData, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl::fromLocalFile(AppPaths::root())); });
    drr->addWidget(openData);
    auto* openLog = new QPushButton(T("Open log file"), data);
    connect(openLog, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Logger::currentLogFile())); });
    drr->addWidget(openLog);
    drr->addStretch();
    data->body()->addLayout(drr);
    l->addWidget(data);

    // About / safety
    auto* about = new Card(T("About & safety"), this);
    about->body()->addWidget(Ui::muted(
        T("D2 Cosmetic Manager %1. Not affiliated with or endorsed by Valve. Dota 2 is a trademark of Valve Corporation.")
            .arg(QStringLiteral(D2CM_VERSION)), about));
    about->body()->addWidget(Ui::muted(
        T("Not implemented by design: DLL or process injection, memory editing, anti-cheat bypass, network manipulation, "
          "item-schema (items_game.txt) unlocking, gameinfo edits and writing mods into the game folder. Valve has not "
          "documented these as permitted and some are known to lead to bans. See docs/SAFETY.md."), about));
    l->addWidget(about);
    l->addStretch();
}

void SettingsPage::onShown()
{
    const DotaInstall& i = m_ctx.install();
    m_dotaStatus->setText(i.found ? T("Found: %1 (version %2)").arg(i.installDir, i.versionKey())
                                  : (i.error.isEmpty() ? T("Detecting…") : T(i.error.toUtf8().constData())));
    reloadDownloads();
}

void SettingsPage::reloadDownloads()
{
    m_downloads->clear();
    for (const DownloadedRelease& d : m_ctx.updates().downloads()) {
        auto* it = new QListWidgetItem(QStringLiteral("%1 · %2 · %3").arg(d.version, QFileInfo(d.file).fileName(), d.created));
        it->setData(Qt::UserRole, d.file);
        m_downloads->addItem(it);
    }
    if (m_downloads->count() == 0) m_downloads->addItem(T("No verified downloads yet."));
}

} // namespace d2cm
