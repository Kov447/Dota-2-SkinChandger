#include "ProfilesPage.h"
#include "core/AppPaths.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "mods/ModTypes.h"
#include "perf/Optimizer.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/widgets/Card.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace d2cm {

ProfilesPage::ProfilesPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Profiles"),
                                  T("Each profile keeps its own cosmetic set and optimization settings. Switch in one click."), false);
    auto* tabs = new QTabWidget(this);
    l->addWidget(tabs, 1);

    // ---------------- Profiles tab
    auto* pt = new QWidget(tabs);
    auto* row = new QHBoxLayout(pt);
    row->setContentsMargins(0, 12, 0, 0);
    row->setSpacing(16);
    auto* left = new QVBoxLayout();
    m_list = new QListWidget(pt);
    m_list->setFixedWidth(280);
    left->addWidget(m_list, 1);
    auto* lb = new QHBoxLayout();
    auto mk = [&](const QString& t, auto fn, QLayout* to) {
        auto* b = new QPushButton(t, pt);
        connect(b, &QPushButton::clicked, this, fn);
        to->addWidget(b);
        return b;
    };
    mk(T("New"), [this] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, T("New profile"), T("Profile name:"), QLineEdit::Normal,
                                                m_ctx.profiles().uniqueName(T("Custom Profile")), &ok);
        if (!ok) return;
        QString err;
        if (!m_ctx.profiles().create(n, &err)) QMessageBox::warning(this, T("Cannot create"), err);
        reloadProfiles();
    }, lb);
    mk(T("Rename"), [this] {
        const auto p = m_ctx.profiles().get(selectedProfileId());
        if (!p) return;
        bool ok = false;
        const QString n = QInputDialog::getText(this, T("Rename profile"), T("New name:"), QLineEdit::Normal, p->name, &ok);
        if (!ok) return;
        QString err;
        if (!m_ctx.profiles().rename(p->id, n, &err)) QMessageBox::warning(this, T("Cannot rename"), err);
        reloadProfiles();
    }, lb);
    mk(T("Duplicate"), [this] {
        const auto p = m_ctx.profiles().get(selectedProfileId());
        if (!p) return;
        QString err;
        if (!m_ctx.profiles().duplicate(p->id, m_ctx.profiles().uniqueName(p->name + T(" copy")), &err))
            QMessageBox::warning(this, T("Cannot duplicate"), err);
        reloadProfiles();
    }, lb);
    left->addLayout(lb);
    auto* lb2 = new QHBoxLayout();
    mk(T("Import…"), [this] {
        const QString f = QFileDialog::getOpenFileName(this, T("Import profile"), QString(), T("Profile (*.d2profile *.json)"));
        if (f.isEmpty()) return;
        QString err;
        QStringList missing;
        const auto id = m_ctx.profiles().importProfile(FileUtil::readFile(f), &err,
                                                       [this](const QString& mid) { return m_ctx.library().get(mid).has_value(); },
                                                       &missing);
        if (!id) QMessageBox::warning(this, T("Import failed"), err);
        else if (!missing.isEmpty())
            QMessageBox::information(this, T("Profile imported"),
                                     T("The profile was imported, but these mods are not in your library and were skipped:\n%1")
                                         .arg(missing.join(QLatin1Char('\n'))));
        reloadProfiles();
    }, lb2);
    mk(T("Export…"), [this] {
        const auto p = m_ctx.profiles().get(selectedProfileId());
        if (!p) return;
        const QString f = QFileDialog::getSaveFileName(this, T("Export profile"),
                                                       AppPaths::exports() + QLatin1Char('/') + FileUtil::sanitizeFileName(p->name) +
                                                           QStringLiteral(".d2profile"),
                                                       T("Profile (*.d2profile)"));
        if (f.isEmpty()) return;
        QString err;
        if (!m_ctx.profiles().exportProfileToFile(p->id, f, &err,
                                                  [this](const QString& id) { return m_ctx.library().activeVersion(id); }))
            QMessageBox::warning(this, T("Export failed"), err);
    }, lb2);
    auto* del = mk(T("Delete"), [this] {
        const auto p = m_ctx.profiles().get(selectedProfileId());
        if (!p) return;
        if (QMessageBox::question(this, T("Delete profile"), T("Delete profile \"%1\"?").arg(p->name)) != QMessageBox::Yes) return;
        QString err;
        if (!m_ctx.profiles().remove(p->id, &err)) QMessageBox::warning(this, T("Cannot delete"), err);
        reloadProfiles();
    }, lb2);
    del->setObjectName(QStringLiteral("DangerButton"));
    left->addLayout(lb2);
    row->addLayout(left);

    auto* detail = new Card(QString(), pt);
    m_header = Ui::sectionTitle(QString(), detail);
    detail->body()->addWidget(m_header);
    auto* activate = Ui::primary(T("Set as active profile"), detail);
    connect(activate, &QPushButton::clicked, this, [this] {
        m_ctx.profiles().setActive(selectedProfileId());
        reloadProfiles();
    });
    detail->addHeaderWidget(activate);
    auto* optRow = new QHBoxLayout();
    optRow->addWidget(new QLabel(T("Optimization profile"), detail));
    m_opt = new QComboBox(detail);
    for (const auto& p : Optimizer::profiles()) m_opt->addItem(T(p.name), p.id);
    optRow->addWidget(m_opt, 1);
    detail->body()->addLayout(optRow);
    auto* lr = new QHBoxLayout();
    lr->addWidget(new QLabel(T("Custom launch options"), detail));
    m_launch = new QLineEdit(detail);
    m_launch->setPlaceholderText(T("Leave empty to use the optimization profile's options"));
    lr->addWidget(m_launch, 1);
    detail->body()->addLayout(lr);
    detail->body()->addWidget(new QLabel(T("Notes"), detail));
    m_notes = new QPlainTextEdit(detail);
    m_notes->setMaximumHeight(80);
    detail->body()->addWidget(m_notes);
    detail->body()->addWidget(Ui::sectionTitle(T("Enabled mods (top = highest priority)"), detail));
    m_mods = new QListWidget(detail);
    detail->body()->addWidget(m_mods, 1);
    auto* mb = new QHBoxLayout();
    auto* up = new QPushButton(T("Move up"), detail);
    connect(up, &QPushButton::clicked, this, [this] { moveMod(-1); });
    auto* down = new QPushButton(T("Move down"), detail);
    connect(down, &QPushButton::clicked, this, [this] { moveMod(1); });
    auto* rm = new QPushButton(T("Disable"), detail);
    connect(rm, &QPushButton::clicked, this, [this] {
        auto* it = m_mods->currentItem();
        if (!it) return;
        m_ctx.profiles().setModEnabled(selectedProfileId(), it->data(Qt::UserRole).toString(), false);
        showProfile();
    });
    mb->addWidget(up);
    mb->addWidget(down);
    mb->addWidget(rm);
    mb->addStretch();
    detail->body()->addLayout(mb);
    detail->body()->addWidget(Ui::hint(T("When two mods replace the same file, the one higher in this list wins."), detail));
    row->addWidget(detail, 1);
    tabs->addTab(pt, T("Profiles"));

    connect(m_list, &QListWidget::currentRowChanged, this, &ProfilesPage::showProfile);
    connect(m_opt, &QComboBox::currentIndexChanged, this, &ProfilesPage::saveDetails);
    connect(m_launch, &QLineEdit::editingFinished, this, &ProfilesPage::saveDetails);
    connect(m_notes, &QPlainTextEdit::textChanged, this, &ProfilesPage::saveDetails);

    // ---------------- Backups tab
    auto* bt = new QWidget(tabs);
    auto* bl = new QVBoxLayout(bt);
    bl->setContentsMargins(0, 12, 0, 0);
    bl->addWidget(Ui::muted(T("Backups are created automatically before every optimization and before every restore. "
                              "Each backup stores SHA-256 checksums that are verified before restoring."), bt));
    m_backups = new QTableWidget(0, 4, bt);
    m_backups->setHorizontalHeaderLabels({T("Date"), T("Label"), T("Type"), T("Files")});
    m_backups->verticalHeader()->hide();
    m_backups->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_backups->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_backups->setSelectionMode(QAbstractItemView::SingleSelection);
    m_backups->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    bl->addWidget(m_backups, 1);
    auto* bb = new QHBoxLayout();
    auto* now = Ui::primary(T("Back up all profiles now"), bt);
    connect(now, &QPushButton::clicked, this, [this] {
        QString err;
        if (!m_ctx.backups().backupProfiles(T("Manual backup"), &err)) QMessageBox::warning(this, T("Backup failed"), err);
        reloadBackups();
    });
    bb->addWidget(now);
    auto* verify = new QPushButton(T("Verify"), bt);
    connect(verify, &QPushButton::clicked, this, [this] {
        QStringList problems;
        if (m_ctx.backups().verify(selectedBackupId(), &problems))
            QMessageBox::information(this, T("Backup OK"), T("All files match their checksums."));
        else QMessageBox::warning(this, T("Backup damaged"), problems.join(QLatin1Char('\n')));
    });
    bb->addWidget(verify);
    auto* restore = new QPushButton(T("Restore"), bt);
    connect(restore, &QPushButton::clicked, this, [this] {
        const auto b = m_ctx.backups().get(selectedBackupId());
        if (!b) return;
        if (b->kind != QLatin1String("profiles") && DotaLocator::isGameRunning()) {
            QMessageBox::warning(this, T("Game is running"), T("Close Dota 2 first: the game rewrites its config files when it exits."));
            return;
        }
        if (QMessageBox::question(this, T("Restore backup"),
                                  T("Restore \"%1\"? The current state is backed up first, so this can be undone.").arg(b->label)) !=
            QMessageBox::Yes)
            return;
        QString err;
        if (m_ctx.backups().restore(b->id, &err)) QMessageBox::information(this, T("Restored"), T("Backup restored."));
        else QMessageBox::warning(this, T("Restore failed"), err);
        reloadBackups();
        reloadProfiles();
    });
    bb->addWidget(restore);
    auto* open = new QPushButton(T("Open folder"), bt);
    connect(open, &QPushButton::clicked, this, [this] {
        const auto b = m_ctx.backups().get(selectedBackupId());
        QDesktopServices::openUrl(QUrl::fromLocalFile(b ? b->dir : AppPaths::backups()));
    });
    bb->addWidget(open);
    bb->addStretch();
    auto* bdel = new QPushButton(T("Delete"), bt);
    bdel->setObjectName(QStringLiteral("DangerButton"));
    connect(bdel, &QPushButton::clicked, this, [this] {
        const int id = selectedBackupId();
        if (id <= 0) return;
        if (QMessageBox::question(this, T("Delete backup"), T("Delete this backup permanently?")) != QMessageBox::Yes) return;
        QString err;
        if (!m_ctx.backups().remove(id, &err)) QMessageBox::warning(this, T("Delete failed"), err);
        reloadBackups();
    });
    bb->addWidget(bdel);
    bl->addLayout(bb);
    tabs->addTab(bt, T("Backups & restore").replace(QLatin1Char('&'), QStringLiteral("&&")));

    connect(&m_ctx.backups(), &BackupManager::changed, this, &ProfilesPage::reloadBackups);
    reloadProfiles();
    reloadBackups();
}

void ProfilesPage::onShown()
{
    reloadProfiles();
    reloadBackups();
}

int ProfilesPage::selectedProfileId() const
{
    auto* it = m_list->currentItem();
    return it ? it->data(Qt::UserRole).toInt() : -1;
}

int ProfilesPage::selectedBackupId() const
{
    const int r = m_backups->currentRow();
    return r < 0 ? -1 : m_backups->item(r, 0)->data(Qt::UserRole).toInt();
}

void ProfilesPage::reloadProfiles()
{
    const int keep = selectedProfileId();
    const int active = m_ctx.activeProfileId();
    m_list->blockSignals(true);
    m_list->clear();
    for (const Profile& p : m_ctx.profiles().list()) {
        auto* it = new QListWidgetItem(p.id == active ? QStringLiteral("● %1").arg(p.name) : QStringLiteral("   %1").arg(p.name));
        it->setData(Qt::UserRole, p.id);
        it->setToolTip(T("%1 mods").arg(p.modIds.size()));
        if (p.id == active) it->setForeground(QColor(0xff, 0x8a, 0x3d));
        m_list->addItem(it);
        if (p.id == (keep > 0 ? keep : active)) m_list->setCurrentItem(it);
    }
    m_list->blockSignals(false);
    showProfile();
}

void ProfilesPage::showProfile()
{
    const auto p = m_ctx.profiles().get(selectedProfileId());
    m_loading = true;
    m_mods->clear();
    if (!p) {
        m_header->setText(QString());
        m_loading = false;
        return;
    }
    m_header->setText(QStringLiteral("%1%2").arg(p->name, p->id == m_ctx.activeProfileId() ? T(" (active)") : QString()));
    const int oi = m_opt->findData(p->optimization());
    m_opt->setCurrentIndex(oi < 0 ? 0 : oi);
    m_launch->setText(p->launchOptions());
    m_notes->setPlainText(p->data.value(QLatin1String("notes")).toString());
    for (const QString& id : p->modIds) {
        const auto rec = m_ctx.library().get(id);
        auto* it = new QListWidgetItem(rec ? QStringLiteral("%1   ·   %2").arg(rec->manifest.name, ModTypes::label(rec->manifest.category))
                                           : T("%1 (missing from library)").arg(id));
        it->setData(Qt::UserRole, id);
        if (!rec) it->setForeground(QColor(0xf4, 0x3f, 0x5e));
        m_mods->addItem(it);
    }
    if (p->modIds.isEmpty()) m_mods->addItem(T("No mods enabled in this profile."));
    m_loading = false;
}

void ProfilesPage::saveDetails()
{
    if (m_loading) return;
    const auto p = m_ctx.profiles().get(selectedProfileId());
    if (!p) return;
    QJsonObject d = p->data;
    d[QLatin1String("optimization")] = m_opt->currentData().toString();
    d[QLatin1String("launchOptions")] = m_launch->text().trimmed();
    d[QLatin1String("notes")] = m_notes->toPlainText();
    if (d != p->data) {
        QSignalBlocker b(&m_ctx.profiles());
        m_ctx.profiles().setData(p->id, d);
    }
}

void ProfilesPage::moveMod(int delta)
{
    const auto p = m_ctx.profiles().get(selectedProfileId());
    const int row = m_mods->currentRow();
    if (!p || row < 0 || row >= p->modIds.size()) return;
    const int to = row + delta;
    if (to < 0 || to >= p->modIds.size()) return;
    QStringList ids = p->modIds;
    ids.move(row, to);
    m_ctx.profiles().setModOrder(p->id, ids);
    showProfile();
    m_mods->setCurrentRow(to);
}

void ProfilesPage::reloadBackups()
{
    const auto list = m_ctx.backups().list();
    m_backups->setRowCount(int(list.size()));
    for (int i = 0; i < list.size(); ++i) {
        const BackupInfo& b = list[i];
        auto* d = new QTableWidgetItem(b.created.toString(QStringLiteral("dd.MM.yyyy HH:mm:ss")));
        d->setData(Qt::UserRole, b.id);
        m_backups->setItem(i, 0, d);
        m_backups->setItem(i, 1, new QTableWidgetItem(b.label));
        m_backups->setItem(i, 2, new QTableWidgetItem(b.kind));
        m_backups->setItem(i, 3, new QTableWidgetItem(QString::number(b.entries.size())));
    }
    m_backups->resizeColumnToContents(0);
}

} // namespace d2cm
