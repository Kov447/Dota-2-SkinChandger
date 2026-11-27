#include "DashboardPage.h"
#include "compat/CompatibilityEngine.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/MainWindow.h"
#include "ui/widgets/Card.h"

#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace d2cm {

DashboardPage::DashboardPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Dashboard"), T("Overview of your game, mods, profile and performance."));

    l->addWidget(Ui::banner(
        T("<b>Account safety first.</b> This app never injects into the game, edits memory or hides itself. "
          "Mods are managed in an isolated library and are not written into the game folder. Valve has not "
          "documented VPK cosmetic mods as permitted, so no tool can be called ban-proof."),
        QStringLiteral("SafetyBanner"), this));

    auto* grid = new QGridLayout();
    grid->setSpacing(14);
    m_game = new StatTile(T("Dota 2 installation"), QStringLiteral("…"), this);
    m_version = new StatTile(T("Game version"), QStringLiteral("…"), this);
    m_app = new StatTile(T("App version"), QStringLiteral(D2CM_VERSION), this);
    m_profile = new StatTile(T("Active profile"), QStringLiteral("…"), this);
    m_mods = new StatTile(T("Enabled mods"), QStringLiteral("0"), this);
    m_warnings = new StatTile(T("Compatibility warnings"), QStringLiteral("0"), this);
    m_bench = new StatTile(T("Last benchmark"), QStringLiteral("—"), this);
    m_hw = new StatTile(T("Hardware class"), QStringLiteral("…"), this);
    const QList<StatTile*> tiles{m_game, m_version, m_app, m_profile, m_mods, m_warnings, m_bench, m_hw};
    for (int i = 0; i < tiles.size(); ++i) grid->addWidget(tiles[i], i / 4, i % 4);
    l->addLayout(grid);

    auto* row = new QHBoxLayout();
    row->setSpacing(14);
    auto* actions = new Card(T("Quick actions"), this);
    auto* ag = new QGridLayout();
    ag->setSpacing(10);
    auto addAction = [&](int r, int c, const QString& icon, const QString& text, auto fn, bool primary = false) {
        auto* b = primary ? Ui::primary(text, actions) : new QPushButton(text, actions);
        b->setIcon(Icons::icon(icon, primary ? Qt::white : QColor(0xe8, 0xea, 0xf1), 18));
        b->setMinimumHeight(40);
        connect(b, &QPushButton::clicked, this, fn);
        ag->addWidget(b, r, c);
    };
    addAction(0, 0, QStringLiteral("import"), T("Import mod"), [this] { Q_EMIT navigateTo(MainWindow::Cosmetics); }, true);
    addAction(0, 1, QStringLiteral("compat"), T("Check compatibility"), [this] { Q_EMIT navigateTo(MainWindow::Compat); });
    addAction(1, 0, QStringLiteral("performance"), T("Optimize FPS"), [this] { Q_EMIT navigateTo(MainWindow::Performance); });
    addAction(1, 1, QStringLiteral("benchmark"), T("Run benchmark"), [this] { Q_EMIT navigateTo(MainWindow::Benchmark); });
    addAction(2, 0, QStringLiteral("export"), T("Back up profiles"), [this] {
        QString err;
        if (m_ctx.backups().backupProfiles(T("Manual backup"), &err))
            QMessageBox::information(this, T("Backup created"), T("All profiles were backed up."));
        else
            QMessageBox::warning(this, T("Backup failed"), err);
    });
    addAction(2, 1, QStringLiteral("refresh"), T("Re-detect game"), [this] { m_ctx.refreshInstall(); });
    actions->body()->addLayout(ag);
    row->addWidget(actions, 1);

    auto* info = new Card(T("System"), this);
    m_hwDetails = Ui::muted(QStringLiteral("…"), info);
    m_hwDetails->setTextInteractionFlags(Qt::TextSelectableByMouse);
    info->body()->addWidget(m_hwDetails);
    m_installDetails = Ui::hint(QString(), info);
    m_installDetails->setTextInteractionFlags(Qt::TextSelectableByMouse);
    info->body()->addWidget(m_installDetails);
    info->body()->addStretch();
    row->addWidget(info, 1);
    l->addLayout(row);
    l->addStretch();

    connect(&m_ctx, &AppContext::installChanged, this, &DashboardPage::refresh);
    connect(&m_ctx, &AppContext::hardwareChanged, this, &DashboardPage::refresh);
    connect(&m_ctx, &AppContext::modsChanged, this, &DashboardPage::refresh);
    connect(&m_ctx, &AppContext::profileChanged, this, &DashboardPage::refresh);
    connect(&m_ctx.benchmark(), &Benchmark::historyChanged, this, &DashboardPage::refresh);
    refresh();
}

void DashboardPage::onShown() { refresh(); }

void DashboardPage::refresh()
{
    const DotaInstall& i = m_ctx.install();
    if (i.found) {
        m_game->setValue(T("Detected"), QStringLiteral("#3ecf8e"));
        m_game->setCaption(i.installDir);
        m_version->setValue(i.versionKey().isEmpty() ? T("unknown") : i.versionKey());
        m_version->setCaption(i.buildId.isEmpty() ? QString() : T("Steam build %1").arg(i.buildId));
        m_installDetails->setText(T("Game folder: %1").arg(i.gameDir));
    } else {
        m_game->setValue(T("Not found"), QStringLiteral("#f5a524"));
        m_game->setCaption(i.error.isEmpty() ? T("Detecting…") : T(i.error.toUtf8().constData()));
        m_version->setValue(QStringLiteral("—"));
        m_version->setCaption(QString());
        m_installDetails->setText(T("Set the game folder manually in Settings if detection fails."));
    }
    const auto prof = m_ctx.profiles().active();
    m_profile->setValue(prof ? prof->name : QStringLiteral("—"));

    const auto enabled = m_ctx.enabledMods();
    m_mods->setValue(QString::number(enabled.size()));
    m_mods->setCaption(T("%1 mods in library").arg(m_ctx.library().count()));

    const CompatReport rep = m_ctx.analyzeActiveProfile();
    int warn = 0;
    for (const auto& m : rep.mods)
        if (m.status != CompatStatus::Compatible) ++warn;
    m_warnings->setValue(QString::number(warn), warn == 0 ? QStringLiteral("#3ecf8e") : CompatibilityEngine::statusColor(rep.worst()));
    m_warnings->setCaption(warn == 0 ? T("No problems detected") : CompatibilityEngine::statusLabel(rep.worst()));

    if (const auto b = m_ctx.benchmark().latest()) {
        m_bench->setValue(QStringLiteral("%1 FPS").arg(b->stats.avgFps, 0, 'f', 0));
        m_bench->setCaption(T("1% low %1 · %2").arg(b->stats.p1Low, 0, 'f', 0).arg(b->created.toString(QStringLiteral("dd.MM.yyyy HH:mm"))));
    } else {
        m_bench->setValue(QStringLiteral("—"));
        m_bench->setCaption(T("No measurements yet"));
    }

    if (m_ctx.hardwareReady()) {
        const HardwareInfo& h = m_ctx.hardware();
        m_hw->setValue(h.tierLabel());
        m_hw->setCaption(h.gpuName);
        QString storage;
        for (const DriveInfo& d : h.drives)
            storage += QStringLiteral("%1 %2 (%3 free)  ").arg(d.root, d.type, FileUtil::formatSize(d.freeBytes));
        m_hwDetails->setText(QStringLiteral("<b>CPU</b> %1 (%2 %3)<br><b>GPU</b> %4%5<br><b>RAM</b> %6 GB<br>"
                                            "<b>OS</b> %7<br><b>%8</b> %9×%10 @ %11 Hz<br><b>%12</b> %13")
                                 .arg(h.cpuName.toHtmlEscaped()).arg(h.cpuCores).arg(T("threads"))
                                 .arg(h.gpuName.isEmpty() ? T("unknown") : h.gpuName.toHtmlEscaped())
                                 .arg(h.gpuVramMB ? QStringLiteral(" · %1 GB VRAM").arg(h.gpuVramMB / 1024.0, 0, 'f', 1) : QString())
                                 .arg(h.ramMB / 1024.0, 0, 'f', 1).arg(h.osName.toHtmlEscaped()).arg(T("Display"))
                                 .arg(h.screenWidth).arg(h.screenHeight).arg(h.refreshRate, 0, 'f', 0)
                                 .arg(T("Storage")).arg(storage.toHtmlEscaped()));
    } else {
        m_hw->setValue(QStringLiteral("…"));
        m_hwDetails->setText(T("Detecting hardware…"));
    }
}

} // namespace d2cm
