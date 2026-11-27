#include "CompatPage.h"
#include "core/AppPaths.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/widgets/Card.h"

#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace d2cm {

namespace {
/// Item views cannot wrap text by width, so long explanations are broken into lines.
QString wrapText(const QString& text, int width = 110)
{
    QStringList lines;
    QString cur;
    for (const QString& w : text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        if (!cur.isEmpty() && cur.size() + 1 + w.size() > width) {
            lines << cur;
            cur.clear();
        }
        cur += (cur.isEmpty() ? QString() : QStringLiteral(" ")) + w;
    }
    if (!cur.isEmpty()) lines << cur;
    return lines.join(QLatin1Char('\n'));
}
} // namespace

CompatPage::CompatPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Compatibility Checker"),
                                  T("Detects conflicts, duplicate files, missing dependencies, outdated and unsafe mods."));
    l->addWidget(Ui::banner(T("<b>\"Compatible\" is not a safety guarantee.</b> The checker applies rules to file paths and "
                              "metadata. Using VPK files does not make a mod VAC-safe, and Valve has not documented cosmetic "
                              "mods as permitted."),
                            QStringLiteral("SafetyBanner"), this));

    auto* bar = new QHBoxLayout();
    m_scope = new QComboBox(this);
    m_scope->addItem(T("Active profile (enabled mods)"), 0);
    m_scope->addItem(T("Entire library"), 1);
    bar->addWidget(m_scope);
    auto* runBtn = Ui::primary(T("Run check"), this);
    runBtn->setIcon(Icons::icon(QStringLiteral("refresh"), Qt::white, 16));
    connect(runBtn, &QPushButton::clicked, this, &CompatPage::run);
    bar->addWidget(runBtn);
    auto* verifyBtn = new QPushButton(T("Verify mod files"), this);
    verifyBtn->setToolTip(T("Re-hash every file and compare it with the checksums recorded at import."));
    connect(verifyBtn, &QPushButton::clicked, this, &CompatPage::verifyFiles);
    bar->addWidget(verifyBtn);
    auto* idx = new QPushButton(T("Load game file index"), this);
    idx->setToolTip(T("Reads the list of files in the game's pak01 so the checker can detect mods that replace nothing."));
    connect(idx, &QPushButton::clicked, this, [this] {
        if (!m_ctx.install().found) {
            QMessageBox::information(this, T("Dota 2 not found"), T("Set the game folder in Settings first."));
            return;
        }
        m_gameIndex->setText(T("Loading game file index…"));
        m_ctx.loadGamePaths();
    });
    bar->addWidget(idx);
    bar->addStretch();
    auto* exp = new QPushButton(T("Export report…"), this);
    exp->setIcon(Icons::icon(QStringLiteral("export")));
    connect(exp, &QPushButton::clicked, this, &CompatPage::exportReport);
    bar->addWidget(exp);
    l->addLayout(bar);
    m_gameIndex = Ui::hint(QString(), this);
    l->addWidget(m_gameIndex);

    auto* grid = new QGridLayout();
    grid->setSpacing(12);
    const QList<CompatStatus> statuses{CompatStatus::Compatible, CompatStatus::Outdated, CompatStatus::Conflict,
                                       CompatStatus::MissingDependency, CompatStatus::Unknown, CompatStatus::Unsafe};
    for (int i = 0; i < statuses.size(); ++i) {
        auto* t = new StatTile(CompatibilityEngine::statusLabel(statuses[i]), QStringLiteral("0"), this);
        m_tiles.insert(int(statuses[i]), t);
        grid->addWidget(t, i / 3, i % 3);
    }
    l->addLayout(grid);

    auto* card = new Card(T("Report"), this);
    m_tree = new QTreeWidget(card);
    m_tree->setHeaderLabels({T("Mod / issue"), T("Status")});
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->setWordWrap(true);
    m_tree->setTextElideMode(Qt::ElideNone);
    m_tree->setMinimumHeight(420);
    card->body()->addWidget(m_tree);
    l->addWidget(card, 1);

    connect(&m_ctx, &AppContext::installChanged, this, [this] { if (isVisible()) run(); });
    connect(&m_ctx, &AppContext::modsChanged, this, [this] { if (isVisible()) run(); });
    connect(&m_ctx, &AppContext::profileChanged, this, [this] { if (isVisible()) run(); });
    connect(&m_ctx, &AppContext::gamePathsChanged, this, [this] {
        m_gameIndex->setText(m_ctx.gamePathsLoaded() ? T("Game file index loaded: %1 files.").arg(m_ctx.gamePaths().size())
                                                     : T("Could not read the game archive."));
        run();
    });
}

void CompatPage::onShown()
{
    if (m_ctx.gamePathsLoaded()) m_gameIndex->setText(T("Game file index loaded: %1 files.").arg(m_ctx.gamePaths().size()));
    else if (m_gameIndex->text().isEmpty()) m_gameIndex->setText(T("Tip: load the game file index for a deeper check."));
    run();
}

void CompatPage::run()
{
    CompatibilityEngine e(m_ctx.library());
    e.setGameVersion(m_ctx.install().found ? m_ctx.install().versionKey() : QString());
    if (m_ctx.gamePathsLoaded()) e.setGamePaths(m_ctx.gamePaths());
    m_report = e.analyze(m_scope->currentData().toInt() == 0 ? m_ctx.enabledMods() : m_ctx.library().list());

    for (auto it = m_tiles.begin(); it != m_tiles.end(); ++it) {
        const int n = m_report.countWith(CompatStatus(it.key()));
        it.value()->setValue(QString::number(n), n ? CompatibilityEngine::statusColor(CompatStatus(it.key())) : QString());
    }
    m_tree->clear();
    if (m_report.mods.isEmpty()) {
        auto* it = new QTreeWidgetItem(m_tree, {T("No mods to check. Enable mods in the active profile or choose \"Entire library\".")});
        it->setForeground(0, QColor(0x8b, 0x93, 0xa7));
        return;
    }
    for (const ModCompat& m : m_report.mods) {
        auto* top = new QTreeWidgetItem(m_tree, {m.modName + QStringLiteral("  (") + m.modId + QLatin1Char(')'),
                                                 CompatibilityEngine::statusLabel(m.status)});
        QFont f = top->font(0);
        f.setBold(true);
        top->setFont(0, f);
        top->setForeground(1, QColor(CompatibilityEngine::statusColor(m.status)));
        if (m.issues.isEmpty()) {
            auto* ok = new QTreeWidgetItem(top, {T("No problems detected by these checks.")});
            ok->setForeground(0, QColor(0x8b, 0x93, 0xa7));
        }
        for (const CompatIssue& i : m.issues) {
            auto* c = new QTreeWidgetItem(top, {i.title, i.advisory ? T("note") : CompatibilityEngine::statusLabel(i.status)});
            c->setForeground(1, QColor(i.advisory ? QStringLiteral("#8b93a7") : CompatibilityEngine::statusColor(i.status)));
            auto* ex = new QTreeWidgetItem(c, {wrapText(i.explanation)});
            ex->setForeground(0, QColor(0xaa, 0xb1, 0xc3));
            ex->setToolTip(0, i.explanation);
            ex->setFirstColumnSpanned(true);
            for (const QString& p : i.paths) {
                auto* pi = new QTreeWidgetItem(c, {QStringLiteral("· ") + p});
                pi->setForeground(0, QColor(0x8b, 0x93, 0xa7));
            }
            c->setExpanded(!i.advisory && i.status >= CompatStatus::Conflict);
        }
        top->setExpanded(m.status != CompatStatus::Compatible);
    }
}

void CompatPage::exportReport()
{
    const QString base = AppPaths::exports() + QStringLiteral("/compatibility_%1")
                                                   .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm")));
    QString selected;
    const QString f = QFileDialog::getSaveFileName(this, T("Export report"), base + QStringLiteral(".html"),
                                                   T("HTML report (*.html);;JSON (*.json);;Text (*.txt)"), &selected);
    if (f.isEmpty()) return;
    QByteArray data;
    if (f.endsWith(QLatin1String(".json"), Qt::CaseInsensitive)) data = m_report.toJson();
    else if (f.endsWith(QLatin1String(".txt"), Qt::CaseInsensitive)) data = m_report.toText().toUtf8();
    else data = m_report.toHtml().toUtf8();
    QString err;
    if (!FileUtil::writeFileAtomic(f, data, &err)) QMessageBox::warning(this, T("Export failed"), err);
    else QDesktopServices::openUrl(QUrl::fromLocalFile(f));
}

void CompatPage::verifyFiles()
{
    CompatibilityEngine e(m_ctx.library());
    QStringList bad;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto mods = m_scope->currentData().toInt() == 0 ? m_ctx.enabledMods() : m_ctx.library().list();
    for (const ModRecord& r : mods) {
        bool ok = true;
        const CompatIssue i = e.verifyIntegrity(r, &ok);
        if (!ok) bad << QStringLiteral("%1: %2").arg(r.manifest.name, i.title);
    }
    QApplication::restoreOverrideCursor();
    if (bad.isEmpty()) QMessageBox::information(this, T("Integrity"), T("All %1 mods match the checksums recorded at import.").arg(mods.size()));
    else QMessageBox::warning(this, T("Integrity problems"), bad.join(QLatin1Char('\n')));
}

} // namespace d2cm
