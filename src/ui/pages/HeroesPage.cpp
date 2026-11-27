#include "HeroesPage.h"
#include "ModDetailsDialog.h"
#include "core/I18n.h"
#include "game/HeroCatalog.h"
#include "mods/ModTypes.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/widgets/Card.h"
#include "ui/widgets/FlowLayout.h"
#include "ui/widgets/ModCard.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace d2cm {

namespace {
QJsonArray combinations(const Profile& p) { return p.data.value(QLatin1String("combinations")).toArray(); }
}

HeroesPage::HeroesPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Heroes"), T("Hero skins, arcanas, immortals, personas, weapons and effects per hero."), false);
    auto* row = new QHBoxLayout();
    row->setSpacing(16);

    auto* left = new QVBoxLayout();
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(T("Find hero…"));
    m_search->addAction(Icons::icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    m_search->setClearButtonEnabled(true);
    left->addWidget(m_search);
    m_list = new QListWidget(this);
    m_list->setFixedWidth(260);
    left->addWidget(m_list, 1);
    m_source = Ui::hint(QString(), this);
    m_source->setFixedWidth(260);
    left->addWidget(m_source);
    row->addLayout(left);

    auto* sa = new QScrollArea(this);
    sa->setObjectName(QStringLiteral("PageScroll"));
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    auto* host = new QWidget(sa);
    host->setObjectName(QStringLiteral("PageRoot"));
    m_detail = new QVBoxLayout(host);
    m_detail->setContentsMargins(0, 0, 8, 0);
    m_detail->setSpacing(14);
    sa->setWidget(host);
    row->addWidget(sa, 1);
    l->addLayout(row, 1);

    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& t) {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setHidden(!m_list->item(i)->text().contains(t, Qt::CaseInsensitive) &&
                                       !m_list->item(i)->data(Qt::UserRole).toString().contains(t, Qt::CaseInsensitive));
    });
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* it) {
        if (it) showHero(it->data(Qt::UserRole).toString());
    });
    connect(&m_ctx, &AppContext::heroesChanged, this, &HeroesPage::reloadHeroes);
    connect(&m_ctx, &AppContext::modsChanged, this, [this] { reloadHeroes(); });
    reloadHeroes();
}

void HeroesPage::onShown()
{
    if (!m_current.isEmpty()) showHero(m_current);
}

void HeroesPage::reloadHeroes()
{
    const QString keep = m_current;
    m_list->clear();
    QHash<QString, int> modCount;
    for (const auto& m : m_ctx.library().list())
        if (!m.manifest.hero.isEmpty()) modCount[m.manifest.hero]++;
    const QStringList names = m_ctx.knownHeroShortNames();
    for (const QString& s : names) {
        const HeroInfo* h = m_ctx.heroes().byShortName(s);
        const QString display = h ? h->displayName : HeroCatalog::prettify(s);
        auto* it = new QListWidgetItem(modCount.value(s) ? QStringLiteral("%1   (%2)").arg(display).arg(modCount.value(s)) : display);
        it->setData(Qt::UserRole, s);
        if (modCount.value(s)) it->setForeground(QColor(0xff, 0xff, 0xff));
        else it->setForeground(QColor(0xaa, 0xb1, 0xc3));
        m_list->addItem(it);
        if (s == keep) m_list->setCurrentItem(it);
    }
    m_source->setText(m_ctx.heroes().isEmpty()
                          ? T("Hero list comes from the game files. Dota 2 was not found, so only heroes referenced by your mods are shown.")
                          : T("%1 heroes read from the installed game (read-only).").arg(m_ctx.heroes().heroes().size()));
    if (m_list->currentRow() < 0 && m_list->count() > 0) m_list->setCurrentRow(0);
    if (m_list->count() == 0) {
        Ui::clearLayout(m_detail);
        m_detail->addWidget(Ui::muted(T("No heroes to show yet."), this));
        m_detail->addStretch();
    }
}

void HeroesPage::showHero(const QString& s)
{
    m_current = s;
    Ui::clearLayout(m_detail);
    QWidget* host = m_detail->parentWidget();
    const HeroInfo* h = m_ctx.heroes().byShortName(s);
    m_detail->addWidget(Ui::title(h ? h->displayName : HeroCatalog::prettify(s), host));
    if (h) {
        QString info = h->primaryAttribute.isEmpty() ? QString() : T(h->primaryAttribute.toUtf8().constData());
        if (!h->roles.isEmpty()) info += (info.isEmpty() ? QString() : QStringLiteral(" · ")) + h->roles.join(QStringLiteral(", "));
        m_detail->addWidget(Ui::muted(info, host));
    }

    QVector<ModRecord> mods;
    for (const auto& m : m_ctx.library().list())
        if (m.manifest.hero == s) mods << m;

    // Combinations
    auto* comboCard = new Card(T("Cosmetic combinations"), host);
    auto* save = new QPushButton(T("Save enabled as combination"), comboCard);
    connect(save, &QPushButton::clicked, this, &HeroesPage::saveCombination);
    comboCard->addHeaderWidget(save);
    const auto prof = m_ctx.profiles().active();
    int combos = 0;
    if (prof) {
        const QJsonArray arr = combinations(*prof);
        for (int i = 0; i < arr.size(); ++i) {
            const QJsonObject c = arr[i].toObject();
            if (c.value(QLatin1String("hero")).toString() != s) continue;
            ++combos;
            auto* r = new QHBoxLayout();
            QStringList ids;
            for (const QJsonValue& v : c.value(QLatin1String("mods")).toArray()) ids << v.toString();
            auto* lbl = new QLabel(QStringLiteral("<b>%1</b> <span style='color:#8b93a7'>· %2</span>")
                                       .arg(c.value(QLatin1String("name")).toString().toHtmlEscaped())
                                       .arg(T("%1 items").arg(ids.size())), comboCard);
            r->addWidget(lbl, 1);
            auto* apply = Ui::primary(T("Apply"), comboCard);
            connect(apply, &QPushButton::clicked, this, [this, ids, s] {
                // Disable other mods of this hero, then enable the combination.
                for (const auto& m : m_ctx.library().list())
                    if (m.manifest.hero == s) m_ctx.setEnabled(m.id(), ids.contains(m.id()));
                showHero(s);
            });
            r->addWidget(apply);
            auto* del = new QPushButton(T("Delete"), comboCard);
            connect(del, &QPushButton::clicked, this, [this, i, s] {
                auto p = m_ctx.profiles().active();
                if (!p) return;
                QJsonObject d = p->data;
                QJsonArray a = d.value(QLatin1String("combinations")).toArray();
                a.removeAt(i);
                d[QLatin1String("combinations")] = a;
                m_ctx.profiles().setData(p->id, d);
                showHero(s);
            });
            r->addWidget(del);
            comboCard->body()->addLayout(r);
        }
    }
    if (combos == 0)
        comboCard->body()->addWidget(Ui::hint(T("Enable the items you like for this hero, then save them as a named combination to switch sets in one click."), comboCard));
    m_detail->addWidget(comboCard);

    if (mods.isEmpty()) {
        m_detail->addWidget(Ui::muted(T("No mods for this hero in your library. Import mods on the Cosmetics page and set their hero."), host));
        m_detail->addStretch();
        return;
    }
    // Group by category in the defined order.
    for (const ModCategory& c : ModTypes::categories()) {
        QVector<ModRecord> inCat;
        for (const auto& m : mods)
            if (m.manifest.category == c.id) inCat << m;
        if (inCat.isEmpty()) continue;
        m_detail->addWidget(Ui::sectionTitle(T(c.label), host));
        auto* gridHost = new QWidget(host);
        auto* flow = new FlowLayout(gridHost, 12);
        for (const auto& m : inCat) {
            auto* card = new ModCard(m, m_ctx.isEnabled(m.id()), gridHost);
            connect(card, &ModCard::enableToggled, this, [this](const QString& id, bool on) { m_ctx.setEnabled(id, on); });
            connect(card, &ModCard::favoriteToggled, this, [this](const QString& id, bool f) {
                QSignalBlocker b(&m_ctx.library());
                m_ctx.library().setFavorite(id, f);
            });
            connect(card, &ModCard::openRequested, this, [this, s](const QString& id) {
                ModDetailsDialog d(m_ctx, id, this);
                d.exec();
                showHero(s);
            });
            flow->addWidget(card);
        }
        m_detail->addWidget(gridHost);
    }
    m_detail->addStretch();
}

void HeroesPage::saveCombination()
{
    auto p = m_ctx.profiles().active();
    if (!p || m_current.isEmpty()) return;
    QStringList ids;
    for (const auto& m : m_ctx.enabledMods())
        if (m.manifest.hero == m_current) ids << m.id();
    if (ids.isEmpty()) {
        QMessageBox::information(this, T("Nothing enabled"), T("Enable at least one item for this hero first."));
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, T("Save combination"), T("Combination name:"), QLineEdit::Normal,
                                               T("My set"), &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    QJsonObject c;
    c[QLatin1String("name")] = name;
    c[QLatin1String("hero")] = m_current;
    c[QLatin1String("mods")] = QJsonArray::fromStringList(ids);
    QJsonObject d = p->data;
    QJsonArray a = d.value(QLatin1String("combinations")).toArray();
    a.append(c);
    d[QLatin1String("combinations")] = a;
    m_ctx.profiles().setData(p->id, d);
    showHero(m_current);
}

} // namespace d2cm
