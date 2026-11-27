#include "PreviewPage.h"
#include "core/I18n.h"
#include "mods/ModTypes.h"
#include "ui/AppContext.h"
#include "ui/widgets/Card.h"
#include "ui/widgets/CompareSlider.h"
#include "ui/widgets/FlowLayout.h"
#include "ui/widgets/ModCard.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QScrollArea>
#include <QTabWidget>
#include <QVBoxLayout>

namespace d2cm {

PreviewPage::PreviewPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Live Preview"),
                                  T("See cosmetics before enabling them: compare original and modified looks, browse "
                                    "screenshots, or combine several items on one board."), false);
    l->addWidget(Ui::banner(T("Preview is image-based. A real-time 3D preview would require decoding Valve's compiled "
                              "Source 2 models and materials and re-implementing the game's shaders, which cannot be "
                              "done reliably; it is therefore not offered. The running game is never touched."),
                            QStringLiteral("SafetyBanner"), this));
    auto* row = new QHBoxLayout();
    row->setSpacing(16);

    auto* left = new QVBoxLayout();
    m_filter = new QComboBox(this);
    m_filter->addItem(T("All cosmetics"), QString());
    m_filter->addItem(T("Heroes & items"), QStringLiteral("group:heroes"));
    m_filter->addItem(T("Ability effects"), QStringLiteral("ability_effect"));
    m_filter->addItem(T("Weather"), QStringLiteral("weather"));
    m_filter->addItem(T("Terrain"), QStringLiteral("terrain"));
    m_filter->addItem(T("Other cosmetics"), QStringLiteral("group:other"));
    left->addWidget(m_filter);
    m_list = new QListWidget(this);
    m_list->setFixedWidth(280);
    left->addWidget(m_list, 1);
    left->addWidget(Ui::hint(T("Tick several mods to preview them together on the Combined tab."), this));
    row->addLayout(left);

    m_tabs = new QTabWidget(this);
    // Compare
    auto* cmp = new QWidget(m_tabs);
    auto* cl = new QVBoxLayout(cmp);
    m_compare = new CompareSlider(cmp);
    m_compare->setEmptyText(T("Select a mod on the left."));
    cl->addWidget(m_compare, 1);
    m_compareNote = Ui::hint(QString(), cmp);
    cl->addWidget(m_compareNote);
    m_tabs->addTab(cmp, T("Original vs modified"));
    // Gallery
    auto* gal = new QWidget(m_tabs);
    auto* gl = new QVBoxLayout(gal);
    m_galleryView = new CompareSlider(gal);
    m_galleryView->setEmptyText(T("This mod has no screenshots."));
    gl->addWidget(m_galleryView, 1);
    m_gallery = new QListWidget(gal);
    m_gallery->setViewMode(QListView::IconMode);
    m_gallery->setIconSize(QSize(144, 81));
    m_gallery->setFixedHeight(112);
    m_gallery->setFlow(QListView::LeftToRight);
    m_gallery->setWrapping(false);
    gl->addWidget(m_gallery);
    m_tabs->addTab(gal, T("Gallery"));
    // Combined board
    auto* sa = new QScrollArea(m_tabs);
    sa->setObjectName(QStringLiteral("PageScroll"));
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    m_board = new QWidget(sa);
    m_board->setObjectName(QStringLiteral("PageRoot"));
    new FlowLayout(m_board, 12);
    sa->setWidget(m_board);
    m_tabs->addTab(sa, T("Combined"));
    row->addWidget(m_tabs, 1);
    l->addLayout(row, 1);

    connect(m_filter, &QComboBox::currentIndexChanged, this, &PreviewPage::reloadList);
    connect(m_list, &QListWidget::currentItemChanged, this, &PreviewPage::updatePreview);
    connect(m_list, &QListWidget::itemChanged, this, &PreviewPage::updatePreview);
    connect(m_gallery, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        m_galleryView->setSingle(QPixmap(it->data(Qt::UserRole).toString()));
    });
    connect(&m_ctx, &AppContext::modsChanged, this, &PreviewPage::reloadList);
    reloadList();
}

void PreviewPage::onShown() { updatePreview(); }

void PreviewPage::reloadList()
{
    const QString f = m_filter->currentData().toString();
    m_list->blockSignals(true);
    m_list->clear();
    for (const ModRecord& m : m_ctx.library().list()) {
        if (f == QLatin1String("group:heroes") && ModTypes::groupOf(m.manifest.category) != ModGroup::Heroes) continue;
        if (f == QLatin1String("group:other") && ModTypes::groupOf(m.manifest.category) != ModGroup::Other) continue;
        if (!f.isEmpty() && !f.startsWith(QLatin1String("group:")) && m.manifest.category != f) continue;
        auto* it = new QListWidgetItem(QIcon(ModCard::thumbnail(m, QSize(48, 27))),
                                       m.manifest.name + QStringLiteral("\n") + ModTypes::label(m.manifest.category));
        it->setData(Qt::UserRole, m.id());
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(m_ctx.isEnabled(m.id()) ? Qt::Checked : Qt::Unchecked);
        m_list->addItem(it);
    }
    m_list->setIconSize(QSize(48, 27));
    m_list->blockSignals(false);
    if (m_list->count()) m_list->setCurrentRow(0);
    updatePreview();
}

void PreviewPage::updatePreview()
{
    // Single-mod views
    QListWidgetItem* cur = m_list->currentItem();
    m_gallery->clear();
    if (!cur) {
        m_compare->setSingle(QPixmap());
        m_galleryView->setSingle(QPixmap());
        m_compareNote->setText(m_list->count() ? QString() : T("Import mods with preview images to use the preview."));
    } else if (const auto rec = m_ctx.library().get(cur->data(Qt::UserRole).toString())) {
        const QPixmap before(rec->absolute(rec->manifest.previewBefore)), after(rec->absolute(rec->manifest.previewAfter));
        const QStringList imgs = rec->previewImagePaths();
        if (!before.isNull() && !after.isNull()) {
            m_compare->setImages(before, after);
            m_compare->setLabels(T("Original"), T("Modified"));
            m_compareNote->setText(T("Drag the divider to compare."));
        } else {
            m_compare->setSingle(imgs.isEmpty() ? ModCard::thumbnail(*rec, QSize(800, 450)) : QPixmap(imgs.first()));
            m_compareNote->setText(T("This mod does not provide an original/modified image pair (previews.before / previews.after in mod.json)."));
        }
        for (const QString& p : imgs) {
            auto* it = new QListWidgetItem(QIcon(QPixmap(p).scaled(288, 162, Qt::KeepAspectRatio, Qt::SmoothTransformation)), QString());
            it->setData(Qt::UserRole, p);
            m_gallery->addItem(it);
        }
        m_galleryView->setSingle(imgs.isEmpty() ? QPixmap() : QPixmap(imgs.first()));
    }

    // Combined board of all checked mods
    auto* flow = static_cast<FlowLayout*>(m_board->layout());
    flow->clear();
    int n = 0;
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem* it = m_list->item(i);
        if (it->checkState() != Qt::Checked) continue;
        const auto rec = m_ctx.library().get(it->data(Qt::UserRole).toString());
        if (!rec) continue;
        auto* tile = new QFrame(m_board);
        tile->setObjectName(QStringLiteral("Card"));
        auto* tl = new QVBoxLayout(tile);
        tl->setContentsMargins(6, 6, 6, 10);
        auto* img = new QLabel(tile);
        img->setPixmap(ModCard::thumbnail(*rec, QSize(320, 180)));
        tl->addWidget(img);
        auto* name = new QLabel(QStringLiteral("<b>%1</b><br><span style='color:#8b93a7'>%2</span>")
                                    .arg(rec->manifest.name.toHtmlEscaped(), ModTypes::label(rec->manifest.category)), tile);
        name->setContentsMargins(6, 0, 6, 0);
        tl->addWidget(name);
        tile->setFixedWidth(334);
        flow->addWidget(tile);
        ++n;
    }
    if (n == 0) {
        auto* empty = Ui::muted(T("Tick mods in the list to build a combined preview."), m_board);
        empty->setFixedWidth(400);
        flow->addWidget(empty);
    }
}

} // namespace d2cm
