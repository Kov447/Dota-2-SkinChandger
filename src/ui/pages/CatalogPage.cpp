#include "CatalogPage.h"
#include "ModDetailsDialog.h"
#include "compat/CompatibilityEngine.h"
#include "core/AppPaths.h"
#include "core/I18n.h"
#include "mods/ModPackager.h"
#include "mods/ModTypes.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/widgets/Card.h"
#include "ui/widgets/FlowLayout.h"
#include "ui/widgets/ModCard.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace d2cm {

CatalogPage::CatalogPage(AppContext& ctx, Mode mode, QWidget* parent) : Page(ctx, parent), m_mode(mode)
{
    QString title = T("Cosmetics"), sub = T("Your local mod library: heroes, environment, couriers, wards, announcers, music and more.");
    if (mode == Mode::Weather) {
        title = T("Weather");
        sub = T("Weather, ambient particles, lighting and day/night appearance mods.");
    } else if (mode == Mode::Terrain) {
        title = T("Terrain");
        sub = T("Terrain and map appearance mods.");
    }
    QVBoxLayout* l = Ui::scaffold(this, title, sub);

    // Toolbar
    auto* bar = new QHBoxLayout();
    bar->setSpacing(10);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(T("Search by name, hero, item or tag…"));
    m_search->addAction(Icons::icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(220);
    bar->addWidget(m_search, 2);
    m_category = new QComboBox(this);
    m_category->addItem(T("All categories"), QString());
    for (const QString& c : allowedCategories()) m_category->addItem(ModTypes::label(c), c);
    bar->addWidget(m_category, 1);
    m_sort = new QComboBox(this);
    m_sort->addItem(T("Sort: name"), 0);
    m_sort->addItem(T("Sort: recently added"), 1);
    m_sort->addItem(T("Sort: category"), 2);
    bar->addWidget(m_sort);
    l->addLayout(bar);

    auto* chips = new QHBoxLayout();
    chips->setSpacing(8);
    m_filter = new QButtonGroup(this);
    const QStringList names{T("All"), T("Favorites"), T("Enabled"), T("Disabled")};
    for (int i = 0; i < names.size(); ++i) {
        auto* c = new QPushButton(names[i], this);
        c->setObjectName(QStringLiteral("Chip"));
        c->setCheckable(true);
        c->setChecked(i == 0);
        m_filter->addButton(c, i);
        chips->addWidget(c);
    }
    chips->addSpacing(12);
    m_count = Ui::hint(QString(), this);
    m_count->setWordWrap(false);
    chips->addWidget(m_count);
    chips->addStretch();
    auto* impFolder = Ui::primary(T("Import mod folder"), this);
    impFolder->setIcon(Icons::icon(QStringLiteral("import"), Qt::white, 18));
    connect(impFolder, &QPushButton::clicked, this, &CatalogPage::importFolder);
    chips->addWidget(impFolder);
    auto* impVpk = new QPushButton(T("Import .vpk"), this);
    connect(impVpk, &QPushButton::clicked, this, &CatalogPage::importVpk);
    chips->addWidget(impVpk);
    auto* build = new QPushButton(T("Export enabled as VPK"), this);
    build->setToolTip(T("Packs the enabled mods of the active profile into one archive in a folder you choose. "
                        "The game folder is never modified."));
    connect(build, &QPushButton::clicked, this, &CatalogPage::buildVpk);
    chips->addWidget(build);
    l->addLayout(chips);

    m_empty = Ui::muted(QString(), this);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setTextFormat(Qt::RichText);
    m_empty->setMinimumHeight(160);
    l->addWidget(m_empty);
    auto* gridHost = new QWidget(this);
    m_flow = new FlowLayout(gridHost, 14);
    l->addWidget(gridHost);
    l->addStretch();

    auto* debounce = new QTimer(this);
    debounce->setSingleShot(true);
    debounce->setInterval(150);
    connect(debounce, &QTimer::timeout, this, &CatalogPage::rebuildGrid);
    connect(m_search, &QLineEdit::textChanged, debounce, qOverload<>(&QTimer::start));
    connect(m_category, &QComboBox::currentIndexChanged, this, &CatalogPage::rebuildGrid);
    connect(m_sort, &QComboBox::currentIndexChanged, this, &CatalogPage::rebuildGrid);
    connect(m_filter, &QButtonGroup::idClicked, this, &CatalogPage::rebuildGrid);
    connect(&m_ctx, &AppContext::modsChanged, this, [this] { m_dirty = true; if (isVisible()) rebuildGrid(); });
    connect(&m_ctx, &AppContext::profileChanged, this, [this] { m_dirty = true; if (isVisible()) rebuildGrid(); });
    connect(&m_ctx, &AppContext::installChanged, this, [this] { m_dirty = true; if (isVisible()) rebuildGrid(); });
    connect(&m_ctx, &AppContext::gamePathsChanged, this, [this] { m_dirty = true; if (isVisible()) rebuildGrid(); });
    rebuildGrid();
}

void CatalogPage::onShown()
{
    if (m_dirty) rebuildGrid();
}

QStringList CatalogPage::allowedCategories() const
{
    switch (m_mode) {
    case Mode::Weather:
        return {QStringLiteral("weather"), QStringLiteral("ambient"), QStringLiteral("lighting"), QStringLiteral("daynight")};
    case Mode::Terrain:
        return {QStringLiteral("terrain"), QStringLiteral("map")};
    case Mode::All:
        break;
    }
    QStringList all;
    for (const auto& c : ModTypes::categories()) all << c.id;
    return all;
}

void CatalogPage::rebuildGrid()
{
    m_dirty = false;
    m_flow->clear();
    const QStringList allowed = allowedCategories();
    const QString cat = m_category->currentData().toString();
    const QString q = m_search->text().trimmed().toLower();
    const int filter = m_filter->checkedId();

    // Status of enabled mods.
    QHash<QString, CompatStatus> status;
    for (const auto& mc : m_ctx.analyzeActiveProfile().mods) status.insert(mc.modId, mc.status);

    QVector<ModRecord> mods = m_ctx.library().list();
    if (m_sort->currentData().toInt() == 1)
        std::sort(mods.begin(), mods.end(), [](const ModRecord& a, const ModRecord& b) { return a.importedAt > b.importedAt; });
    else if (m_sort->currentData().toInt() == 2)
        std::stable_sort(mods.begin(), mods.end(), [](const ModRecord& a, const ModRecord& b) {
            return a.manifest.category < b.manifest.category;
        });

    int shown = 0, total = 0;
    for (const ModRecord& m : mods) {
        if (!allowed.contains(m.manifest.category)) continue;
        ++total;
        if (!cat.isEmpty() && m.manifest.category != cat) continue;
        const bool enabled = m_ctx.isEnabled(m.id());
        if (filter == 1 && !m.favorite) continue;
        if (filter == 2 && !enabled) continue;
        if (filter == 3 && enabled) continue;
        if (!q.isEmpty()) {
            const QString hay = (m.manifest.name + QLatin1Char(' ') + m.manifest.hero + QLatin1Char(' ') +
                                 m.manifest.description + QLatin1Char(' ') + m.manifest.tags.join(QLatin1Char(' ')) +
                                 QLatin1Char(' ') + ModTypes::label(m.manifest.category) + QLatin1Char(' ') + m.id())
                                    .toLower();
            if (!hay.contains(q)) continue;
        }
        auto* card = new ModCard(m, enabled);
        if (status.contains(m.id())) {
            const CompatStatus s = status.value(m.id());
            card->setStatus(CompatibilityEngine::statusLabel(s), CompatibilityEngine::statusColor(s));
        }
        connect(card, &ModCard::enableToggled, this, [this](const QString& id, bool on) {
            m_ctx.setEnabled(id, on);
        });
        connect(card, &ModCard::favoriteToggled, this, [this](const QString& id, bool f) {
            QSignalBlocker b(&m_ctx.library());
            m_ctx.library().setFavorite(id, f);
        });
        connect(card, &ModCard::openRequested, this, &CatalogPage::openDetails);
        m_flow->addWidget(card);
        ++shown;
    }
    m_count->setText(T("%1 of %2 shown").arg(shown).arg(total));
    if (total == 0) {
        m_empty->setText(T("<p style='font-size:13pt;color:#fff'>Your library is empty</p>"
                           "<p>Import a mod folder that contains a <b>mod.json</b>, or a single <b>.vpk</b> file.<br>"
                           "Mods are copied into the app's own library; the game folder is not changed.<br>"
                           "See docs/MOD_FORMAT.md for the mod.json format.</p>"));
        m_empty->show();
    } else if (shown == 0) {
        m_empty->setText(T("No mods match the current filters."));
        m_empty->show();
    } else {
        m_empty->hide();
    }
}

void CatalogPage::openDetails(const QString& id)
{
    ModDetailsDialog d(m_ctx, id, this);
    d.exec();
    rebuildGrid();
}

void CatalogPage::importFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, T("Select a mod folder (with mod.json)"));
    if (dir.isEmpty()) return;
    QString err;
    const auto id = m_ctx.library().importFolder(dir, &err);
    if (!id) {
        QMessageBox::warning(this, T("Import failed"), err);
        return;
    }
    if (QMessageBox::question(this, T("Mod imported"), T("Imported '%1'. Enable it in the active profile?").arg(*id)) ==
        QMessageBox::Yes)
        m_ctx.setEnabled(*id, true);
}

void CatalogPage::importVpk()
{
    const QString file = QFileDialog::getOpenFileName(this, T("Select a VPK archive"), QString(), T("VPK archives (*.vpk)"));
    if (file.isEmpty()) return;
    ModManifest meta;
    meta.name = QFileInfo(file).completeBaseName();
    meta.id = ModManifest::makeId(meta.name);
    meta.gameVersion = m_ctx.install().versionKey();
    if (m_mode == Mode::Weather) meta.category = QStringLiteral("weather");
    if (m_mode == Mode::Terrain) meta.category = QStringLiteral("terrain");
    ModMetadataDialog dlg(m_ctx, meta, true, this);
    dlg.setWindowTitle(T("Describe the imported mod"));
    if (dlg.exec() != QDialog::Accepted) return;
    QString err;
    const auto id = m_ctx.library().importVpk(file, dlg.manifest(), &err);
    if (!id) QMessageBox::warning(this, T("Import failed"), err);
}

void CatalogPage::buildVpk()
{
    const auto enabled = m_ctx.enabledMods();
    if (enabled.isEmpty()) {
        QMessageBox::information(this, T("Nothing to export"), T("Enable at least one mod in the active profile first."));
        return;
    }
    const QString suggested = AppPaths::exports() + QStringLiteral("/d2cm_%1.vpk")
                                                        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm")));
    QString out = QFileDialog::getSaveFileName(this, T("Save combined VPK"), suggested, T("VPK archives (*.vpk)"));
    if (out.isEmpty()) return;
    if (!m_ctx.install().installDir.isEmpty() && out.startsWith(m_ctx.install().installDir, Qt::CaseInsensitive)) {
        QMessageBox::warning(this, T("Not allowed"),
                             T("Saving into the Dota 2 folder is disabled. Writing files into the game folder is not "
                               "documented as permitted by Valve. Choose another location."));
        return;
    }
    ModPackager packer(m_ctx.library());
    const PackResult r = packer.pack(enabled, out);
    if (!r.ok) {
        QMessageBox::warning(this, T("Export failed"), r.error);
        return;
    }
    QString msg = T("Packed %1 files (%2 MB) into %3.").arg(r.fileCount).arg(r.bytes / 1048576.0, 0, 'f', 1).arg(r.outputPath);
    if (!r.overrides.isEmpty())
        msg += QStringLiteral("\n\n") + T("%1 files were provided by more than one mod; the higher-priority mod won.").arg(r.overrides.size());
    QMessageBox box(QMessageBox::Information, T("Export complete"), msg, QMessageBox::Ok, this);
    auto* open = box.addButton(T("Open folder"), QMessageBox::ActionRole);
    box.exec();
    if (box.clickedButton() == open) QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(out).absolutePath()));
}

} // namespace d2cm
