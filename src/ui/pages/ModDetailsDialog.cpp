#include "ModDetailsDialog.h"
#include "compat/CompatibilityEngine.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "game/HeroCatalog.h"
#include "mods/ModTypes.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/widgets/Card.h"
#include "ui/widgets/CompareSlider.h"
#include "ui/widgets/ModCard.h"
#include "ui/widgets/StatusBadge.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace d2cm {

// ---------------------------------------------------------------- metadata
ModMetadataDialog::ModMetadataDialog(AppContext& ctx, const ModManifest& m, bool allowIdEdit, QWidget* parent)
    : QDialog(parent), m_base(m)
{
    setWindowTitle(T("Edit mod details"));
    setMinimumWidth(520);
    auto* l = new QVBoxLayout(this);
    auto* f = new QFormLayout();
    f->setSpacing(10);
    m_id = new QLineEdit(m.id, this);
    m_id->setEnabled(allowIdEdit);
    m_name = new QLineEdit(m.name, this);
    m_version = new QLineEdit(m.version, this);
    m_version->setEnabled(allowIdEdit);
    m_author = new QLineEdit(m.author, this);
    m_gameVersion = new QLineEdit(m.gameVersion, this);
    m_gameVersion->setPlaceholderText(T("e.g. %1 (current game)").arg(ctx.install().versionKey()));
    m_tags = new QLineEdit(m.tags.join(QStringLiteral(", ")), this);
    m_category = new QComboBox(this);
    for (const auto& c : ModTypes::categories()) {
        m_category->addItem(ModTypes::groupLabel(c.group) + QStringLiteral(" › ") + T(c.label), c.id);
        if (c.id == m.category) m_category->setCurrentIndex(m_category->count() - 1);
    }
    m_hero = new QComboBox(this);
    m_hero->setEditable(true);
    m_hero->addItem(T("(none)"), QString());
    for (const QString& h : ctx.knownHeroShortNames()) {
        const HeroInfo* hi = ctx.heroes().byShortName(h);
        m_hero->addItem(hi ? hi->displayName : HeroCatalog::prettify(h), h);
        if (h == m.hero) m_hero->setCurrentIndex(m_hero->count() - 1);
    }
    if (!m.hero.isEmpty() && m_hero->currentIndex() == 0) m_hero->setEditText(m.hero);
    m_desc = new QPlainTextEdit(m.description, this);
    m_desc->setMinimumHeight(90);
    f->addRow(T("Id"), m_id);
    f->addRow(T("Name"), m_name);
    f->addRow(T("Version"), m_version);
    f->addRow(T("Category"), m_category);
    f->addRow(T("Hero"), m_hero);
    f->addRow(T("Author"), m_author);
    f->addRow(T("Target game version"), m_gameVersion);
    f->addRow(T("Tags"), m_tags);
    f->addRow(T("Description"), m_desc);
    l->addLayout(f);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(bb, &QDialogButtonBox::accepted, this, [this] {
        const QStringList p = manifest().validate();
        if (!p.isEmpty()) {
            QMessageBox::warning(this, T("Invalid details"), p.join(QLatin1Char('\n')));
            return;
        }
        accept();
    });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(bb);
}

ModManifest ModMetadataDialog::manifest() const
{
    ModManifest m = m_base;
    m.id = m_id->text().trimmed();
    m.name = m_name->text().trimmed();
    m.version = m_version->text().trimmed();
    m.author = m_author->text().trimmed();
    m.gameVersion = m_gameVersion->text().trimmed();
    m.category = m_category->currentData().toString();
    const int hi = m_hero->currentIndex();
    QString hero = (hi >= 0 && m_hero->itemText(hi) == m_hero->currentText()) ? m_hero->currentData().toString()
                                                                              : m_hero->currentText();
    m.hero = HeroCatalog::toShortName(hero);
    if (m.hero == T("(none)").toLower()) m.hero.clear();
    m.description = m_desc->toPlainText();
    m.tags.clear();
    for (const QString& t : m_tags->text().split(QLatin1Char(','), Qt::SkipEmptyParts)) m.tags << t.trimmed();
    return m;
}

// ---------------------------------------------------------------- details
ModDetailsDialog::ModDetailsDialog(AppContext& ctx, const QString& modId, QWidget* parent)
    : QDialog(parent), m_ctx(ctx), m_id(modId)
{
    setWindowTitle(T("Mod details"));
    resize(980, 720);
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    auto* sa = new QScrollArea(this);
    sa->setObjectName(QStringLiteral("PageScroll"));
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    l->addWidget(sa);
    m_content = new QWidget(sa);
    m_content->setObjectName(QStringLiteral("PageRoot"));
    sa->setWidget(m_content);
    new QVBoxLayout(m_content);
    load();
}

void ModDetailsDialog::load()
{
    auto* l = static_cast<QVBoxLayout*>(m_content->layout());
    Ui::clearLayout(l);
    l->setContentsMargins(28, 24, 28, 24);
    l->setSpacing(16);
    const auto rec = m_ctx.library().get(m_id);
    if (!rec) {
        l->addWidget(Ui::muted(T("This mod is no longer in the library."), m_content));
        return;
    }
    const ModManifest& m = rec->manifest;

    // Header
    auto* head = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    titleCol->addWidget(Ui::title(m.name, m_content));
    QString sub = ModTypes::groupLabel(ModTypes::groupOf(m.category)) + QStringLiteral(" › ") + ModTypes::label(m.category);
    if (!m.hero.isEmpty()) {
        const HeroInfo* hi = m_ctx.heroes().byShortName(m.hero);
        sub += QStringLiteral(" · ") + (hi ? hi->displayName : HeroCatalog::prettify(m.hero));
    }
    titleCol->addWidget(Ui::muted(sub, m_content));
    head->addLayout(titleCol, 1);
    auto* fav = new QToolButton(m_content);
    fav->setIcon(Icons::icon(rec->favorite ? QStringLiteral("star-filled") : QStringLiteral("star"),
                             rec->favorite ? QColor(0xd8, 0xb2, 0x5e) : QColor(0x8b, 0x93, 0xa7), 24));
    fav->setIconSize(QSize(24, 24));
    fav->setToolTip(T("Favorite"));
    connect(fav, &QToolButton::clicked, this, [this, f = rec->favorite] {
        m_ctx.library().setFavorite(m_id, !f);
        load();
    });
    head->addWidget(fav);
    auto* enabled = new QCheckBox(T("Enabled in active profile"), m_content);
    enabled->setChecked(m_ctx.isEnabled(m_id));
    connect(enabled, &QCheckBox::toggled, this, [this](bool on) {
        m_ctx.setEnabled(m_id, on);
        load();
    });
    head->addWidget(enabled);
    l->addLayout(head);

    // Preview + info
    auto* row = new QHBoxLayout();
    row->setSpacing(16);
    auto* prevCard = new Card(T("Preview"), m_content);
    auto* slider = new CompareSlider(prevCard);
    slider->setMinimumHeight(300);
    const QPixmap before(rec->absolute(m.previewBefore)), after(rec->absolute(m.previewAfter));
    const QStringList imgs = rec->previewImagePaths();
    if (!before.isNull() && !after.isNull()) {
        slider->setImages(before, after);
        slider->setLabels(T("Original"), T("Modified"));
    } else if (!imgs.isEmpty()) {
        slider->setSingle(QPixmap(imgs.first()));
    } else {
        slider->setSingle(ModCard::thumbnail(*rec, QSize(640, 360)));
    }
    prevCard->body()->addWidget(slider);
    if (imgs.size() > 1) {
        auto* thumbs = new QListWidget(prevCard);
        thumbs->setViewMode(QListView::IconMode);
        thumbs->setIconSize(QSize(120, 68));
        thumbs->setFixedHeight(100);
        thumbs->setFlow(QListView::LeftToRight);
        thumbs->setWrapping(false);
        for (const QString& p : imgs) {
            auto* it = new QListWidgetItem(QIcon(QPixmap(p).scaled(240, 136, Qt::KeepAspectRatio, Qt::SmoothTransformation)), QString());
            it->setData(Qt::UserRole, p);
            thumbs->addItem(it);
        }
        connect(thumbs, &QListWidget::itemClicked, slider, [slider](QListWidgetItem* it) {
            slider->setSingle(QPixmap(it->data(Qt::UserRole).toString()));
        });
        prevCard->body()->addWidget(thumbs);
    }
    if (imgs.isEmpty())
        prevCard->body()->addWidget(Ui::hint(T("This mod ships no preview images; generated cover art is shown instead."), prevCard));
    row->addWidget(prevCard, 3);

    auto* info = new Card(T("Information"), m_content);
    auto* form = new QFormLayout();
    form->setSpacing(8);
    auto addRow = [&](const QString& k, const QString& v) {
        auto* val = new QLabel(v.isEmpty() ? QStringLiteral("—") : v, info);
        val->setWordWrap(true);
        val->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto* key = new QLabel(k, info);
        key->setObjectName(QStringLiteral("Muted"));
        form->addRow(key, val);
    };
    addRow(T("Id"), m.id);
    addRow(T("Author"), m.author);
    addRow(T("Target game version"), m.gameVersion.isEmpty() ? T("not specified") : m.gameVersion);
    addRow(T("Installed game version"), m_ctx.install().versionKey());
    addRow(T("Installation"), T("In library · %1 files · %2").arg(rec->fileCount).arg(FileUtil::formatSize(rec->totalSize)));
    addRow(T("Storage"), m.vpk.isEmpty() ? T("Loose files") : T("Packed VPK"));
    addRow(T("Imported"), rec->importedAt.toString(QStringLiteral("dd.MM.yyyy HH:mm")));
    addRow(T("Tags"), m.tags.join(QStringLiteral(", ")));
    info->body()->addLayout(form);

    // Versions
    auto* verRow = new QHBoxLayout();
    auto* verCombo = new QComboBox(info);
    for (const QString& v : m_ctx.library().versions(m_id)) {
        verCombo->addItem(v == m.version ? T("%1 (active)").arg(v) : v, v);
        if (v == m.version) verCombo->setCurrentIndex(verCombo->count() - 1);
    }
    verRow->addWidget(new QLabel(T("Version"), info));
    verRow->addWidget(verCombo, 1);
    auto* activate = new QPushButton(T("Use this version"), info);
    connect(activate, &QPushButton::clicked, this, [this, verCombo] {
        m_ctx.library().setActiveVersion(m_id, verCombo->currentData().toString());
        load();
    });
    verRow->addWidget(activate);
    info->body()->addLayout(verRow);
    info->body()->addWidget(Ui::hint(T("Older versions are kept so you can roll back after an update."), info));
    info->body()->addStretch();
    row->addWidget(info, 2);
    l->addLayout(row);

    // Description
    auto* desc = new Card(T("Description"), m_content);
    desc->body()->addWidget(Ui::muted(m.description.isEmpty() ? T("No description.") : m.description, desc));
    if (!m.changelog.isEmpty()) {
        desc->body()->addWidget(Ui::sectionTitle(T("Changelog"), desc));
        desc->body()->addWidget(Ui::muted(m.changelog, desc));
    }
    l->addWidget(desc);

    // Compatibility for this mod in the active profile context
    auto* comp = new Card(T("Compatibility"), m_content);
    CompatibilityEngine eng(m_ctx.library());
    eng.setGameVersion(m_ctx.install().found ? m_ctx.install().versionKey() : QString());
    if (m_ctx.gamePathsLoaded()) eng.setGamePaths(m_ctx.gamePaths());
    QVector<ModRecord> set = m_ctx.enabledMods();
    bool present = false;
    for (const auto& r : set) present = present || r.id() == m_id;
    if (!present) set.append(*rec);   // evaluate as if it were enabled
    const CompatReport rep = eng.analyze(set);
    for (const ModCompat& mc : rep.mods) {
        if (mc.modId != m_id) continue;
        auto* badge = new StatusBadge(CompatibilityEngine::statusLabel(mc.status), CompatibilityEngine::statusColor(mc.status), comp);
        comp->addHeaderWidget(badge);
        if (mc.issues.isEmpty())
            comp->body()->addWidget(Ui::muted(T("No problems detected by the checks. This is not a guarantee that Valve permits the mod."), comp));
        for (const CompatIssue& i : mc.issues) {
            auto* lbl = new QLabel(QStringLiteral("<b style='color:%1'>%2</b> — %3%4")
                                       .arg(i.advisory ? QStringLiteral("#8b93a7") : CompatibilityEngine::statusColor(i.status),
                                            i.title.toHtmlEscaped(), i.explanation.toHtmlEscaped(),
                                            i.paths.isEmpty() ? QString()
                                                              : QStringLiteral("<br><span style='color:#8b93a7'>") +
                                                                    i.paths.mid(0, 6).join(QStringLiteral(", ")).toHtmlEscaped() +
                                                                    (i.paths.size() > 6 ? QStringLiteral(" …") : QString()) +
                                                                    QStringLiteral("</span>")),
                                   comp);
            lbl->setWordWrap(true);
            comp->body()->addWidget(lbl);
        }
    }
    if (!present) comp->body()->addWidget(Ui::hint(T("Evaluated as if the mod were enabled in the active profile."), comp));
    l->addWidget(comp);

    // Files
    auto* filesCard = new Card(T("Files"), m_content);
    auto* list = new QListWidget(filesCard);
    list->setMaximumHeight(200);
    for (const ModFile& f : m_ctx.library().files(m_id))
        list->addItem(QStringLiteral("%1   ·   %2").arg(f.path, FileUtil::formatSize(f.size)));
    filesCard->body()->addWidget(list);
    l->addWidget(filesCard);

    // Actions
    auto* actions = new QHBoxLayout();
    auto* edit = new QPushButton(T("Edit details"), m_content);
    connect(edit, &QPushButton::clicked, this, [this, rec] {
        ModMetadataDialog d(m_ctx, rec->manifest, false, this);
        if (d.exec() != QDialog::Accepted) return;
        QString err;
        if (!m_ctx.library().updateMetadata(d.manifest(), &err)) QMessageBox::warning(this, T("Save failed"), err);
        load();
    });
    actions->addWidget(edit);
    auto* exp = new QPushButton(T("Export mod"), m_content);
    connect(exp, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, T("Export to folder"));
        if (dir.isEmpty()) return;
        QString err;
        if (m_ctx.library().exportMod(m_id, dir, &err)) QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
        else QMessageBox::warning(this, T("Export failed"), err);
    });
    actions->addWidget(exp);
    auto* openDir = new QPushButton(T("Open library folder"), m_content);
    connect(openDir, &QPushButton::clicked, this, [dir = rec->installDir] { QDesktopServices::openUrl(QUrl::fromLocalFile(dir)); });
    actions->addWidget(openDir);
    actions->addStretch();
    auto* delVer = new QPushButton(T("Delete this version"), m_content);
    delVer->setObjectName(QStringLiteral("DangerButton"));
    connect(delVer, &QPushButton::clicked, this, [this, v = m.version] {
        if (QMessageBox::question(this, T("Delete version"), T("Delete version %1 from the library?").arg(v)) != QMessageBox::Yes) return;
        QString err;
        if (!m_ctx.library().removeVersion(m_id, v, &err)) QMessageBox::warning(this, T("Delete failed"), err);
        if (!m_ctx.library().get(m_id)) accept();
        else load();
    });
    actions->addWidget(delVer);
    auto* del = new QPushButton(T("Remove mod"), m_content);
    del->setObjectName(QStringLiteral("DangerButton"));
    connect(del, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, T("Remove mod"), T("Remove this mod and all its versions from the library?")) != QMessageBox::Yes)
            return;
        QString err;
        if (!m_ctx.library().remove(m_id, &err)) QMessageBox::warning(this, T("Remove failed"), err);
        accept();
    });
    actions->addWidget(del);
    auto* close = Ui::primary(T("Close"), m_content);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    actions->addWidget(close);
    l->addLayout(actions);
}

} // namespace d2cm
