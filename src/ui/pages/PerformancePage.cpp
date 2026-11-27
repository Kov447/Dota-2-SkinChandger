#include "PerformancePage.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "perf/Optimizer.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/MainWindow.h"
#include "ui/widgets/Card.h"
#include "ui/widgets/LineChart.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace d2cm {

namespace {
QTableWidget* makeTable(const QStringList& headers, QWidget* parent)
{
    auto* t = new QTableWidget(0, int(headers.size()), parent);
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setAlternatingRowColors(true);
    t->horizontalHeader()->setStretchLastSection(true);
    t->setWordWrap(true);
    return t;
}
QString targetLabel(SettingTarget t)
{
    switch (t) {
    case SettingTarget::Autoexec: return QStringLiteral("autoexec.cfg");
    case SettingTarget::Video: return QStringLiteral("video.txt");
    case SettingTarget::LaunchOption: return T("Launch options");
    }
    return {};
}
} // namespace

PerformancePage::PerformancePage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Performance"),
                                  T("Hardware analysis, live monitoring and safe, reversible config optimization."));
    l->addWidget(Ui::banner(
        T("The optimizer only edits your own Dota 2 config files (autoexec.cfg and existing keys in video.txt) and "
          "always makes a backup first. It does not touch the registry, Windows services, Defender or drivers. "
          "Real gains depend on your bottleneck; measure them on the Benchmark page."),
        QStringLiteral("SafetyBanner"), this));

    auto* top = new QHBoxLayout();
    top->setSpacing(14);
    auto* hw = new Card(T("Hardware"), this);
    m_hw = Ui::muted(T("Detecting hardware…"), hw);
    m_hw->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hw->body()->addWidget(m_hw);
    m_recommend = new QLabel(hw);
    m_recommend->setWordWrap(true);
    hw->body()->addWidget(m_recommend);
    hw->body()->addStretch();
    top->addWidget(hw, 2);

    auto* mon = new Card(T("Live system monitor"), this);
    m_chart = new LineChart(mon);
    m_chart->setYRange(0, 100);
    m_chart->setUnit(QStringLiteral("%"));
    m_chart->setEmptyText(T("Collecting samples…"));
    m_chart->setSeries({{T("CPU"), QColor(0xf0, 0x4a, 0x3c), {}, true},
                        {T("GPU"), QColor(0x5b, 0x9c, 0xff), {}, true},
                        {T("RAM"), QColor(0x3e, 0xcf, 0x8e), {}, false}});
    m_chart->setMinimumHeight(200);
    mon->body()->addWidget(m_chart);
    mon->body()->addWidget(Ui::hint(T("GPU utilisation uses Windows performance counters and may be unavailable on some systems. "
                                      "For FPS and frame times use the Benchmark page."), mon));
    top->addWidget(mon, 3);
    l->addLayout(top);

    connect(&m_ctx.monitor(), &SystemMonitor::sampled, this, [this](const SystemSample& s) {
        m_chart->appendValue(0, std::max(0.0, s.cpuPercent));
        m_chart->appendValue(1, std::max(0.0, s.gpuPercent));
        m_chart->appendValue(2, s.memTotalMB ? 100.0 * s.memUsedMB / s.memTotalMB : 0);
    });

    // Optimization profiles
    auto* opt = new Card(T("Optimization profiles"), this);
    auto* grid = new QGridLayout();
    grid->setSpacing(10);
    m_profiles = new QButtonGroup(this);
    int i = 0;
    for (const OptimizerProfile& p : Optimizer::profiles()) {
        auto* rb = new QRadioButton(T(p.name), opt);
        rb->setProperty("profileId", p.id);
        rb->setToolTip(T(p.summary));
        m_profiles->addButton(rb, i);
        grid->addWidget(rb, i / 3, i % 3);
        ++i;
    }
    opt->body()->addLayout(grid);
    m_profileSummary = Ui::muted(QString(), opt);
    opt->body()->addWidget(m_profileSummary);
    m_changes = makeTable({T("Setting"), T("Where"), T("Current"), T("New value"), T("What it does")}, opt);
    m_changes->setMinimumHeight(300);
    m_changes->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_changes->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_changes->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_changes->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    opt->body()->addWidget(m_changes);

    auto* resRow = new QHBoxLayout();
    resRow->addWidget(new QLabel(T("Resolution"), opt));
    m_resolution = new QComboBox(opt);
    m_resolution->addItem(T("Keep current"), QSize());
    resRow->addWidget(m_resolution);
    resRow->addSpacing(20);
    resRow->addWidget(new QLabel(T("Launch options"), opt));
    m_launch = new QLineEdit(opt);
    m_launch->setReadOnly(true);
    resRow->addWidget(m_launch, 1);
    auto* copy = new QPushButton(T("Copy"), opt);
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_launch->text());
        m_status->setText(T("Launch options copied. In Steam: Dota 2 → Properties → General → Launch options."));
    });
    resRow->addWidget(copy);
    opt->body()->addLayout(resRow);

    auto* btns = new QHBoxLayout();
    auto* applyBtn = Ui::primary(T("Apply profile"), opt);
    applyBtn->setIcon(Icons::icon(QStringLiteral("check"), Qt::white, 18));
    connect(applyBtn, &QPushButton::clicked, this, &PerformancePage::apply);
    btns->addWidget(applyBtn);
    auto* restore = new QPushButton(T("Restore last backup"), opt);
    connect(restore, &QPushButton::clicked, this, [this] {
        if (DotaLocator::isGameRunning()) {
            QMessageBox::warning(this, T("Game is running"), T("Close Dota 2 first: the game rewrites its config files when it exits."));
            return;
        }
        Optimizer o(m_ctx.install());
        QString err;
        if (o.restoreLastBackup(m_ctx.backups(), &err)) m_status->setText(T("Previous config files restored."));
        else QMessageBox::warning(this, T("Restore failed"), err);
        refreshPreview();
        refreshVideo();
    });
    btns->addWidget(restore);
    auto* defaults = new QPushButton(T("Restore defaults"), opt);
    defaults->setToolTip(T("Removes every setting this app added to autoexec.cfg. Your own lines are kept."));
    connect(defaults, &QPushButton::clicked, this, [this] {
        if (DotaLocator::isGameRunning()) {
            QMessageBox::warning(this, T("Game is running"), T("Close Dota 2 first: the game rewrites its config files when it exits."));
            return;
        }
        Optimizer o(m_ctx.install());
        QString err;
        if (o.removeManagedBlock(m_ctx.backups(), &err))
            m_status->setText(T("App settings removed from autoexec.cfg. The game will use its own defaults for them."));
        else QMessageBox::warning(this, T("Failed"), err);
        refreshPreview();
    });
    btns->addWidget(defaults);
    auto* bench = new QPushButton(T("Compare with benchmark"), opt);
    connect(bench, &QPushButton::clicked, this, [this] { Q_EMIT navigateTo(MainWindow::Benchmark); });
    btns->addWidget(bench);
    btns->addStretch();
    opt->body()->addLayout(btns);
    m_status = Ui::hint(QString(), opt);
    opt->body()->addWidget(m_status);
    l->addWidget(opt);

    auto* bottom = new QHBoxLayout();
    bottom->setSpacing(14);
    auto* procCard = new Card(T("Background resource usage"), this);
    m_procs = makeTable({T("Process"), T("Memory"), T("PID")}, procCard);
    m_procs->setMinimumHeight(260);
    procCard->body()->addWidget(m_procs);
    procCard->body()->addWidget(Ui::hint(T("Read-only list of the processes using the most memory. Close heavy apps you do not "
                                          "need while playing; the app never terminates processes for you."), procCard));
    bottom->addWidget(procCard, 1);
    auto* videoCard = new Card(T("Current video settings (video.txt)"), this);
    m_video = makeTable({T("Key"), T("Value")}, videoCard);
    m_video->setMinimumHeight(260);
    videoCard->body()->addWidget(m_video);
    bottom->addWidget(videoCard, 1);
    l->addLayout(bottom);

    m_procTimer = new QTimer(this);
    m_procTimer->setInterval(4000);
    connect(m_procTimer, &QTimer::timeout, this, &PerformancePage::refreshProcesses);

    connect(m_profiles, &QButtonGroup::idClicked, this, [this] {
        refreshPreview();
        if (auto p = m_ctx.profiles().active()) {
            QJsonObject d = p->data;
            d[QLatin1String("optimization")] = selectedProfile();
            m_ctx.profiles().setData(p->id, d);
        }
    });
    connect(&m_ctx, &AppContext::hardwareChanged, this, &PerformancePage::refreshHardware);
    connect(&m_ctx, &AppContext::installChanged, this, [this] { refreshPreview(); refreshVideo(); });

    // Initial selection: profile's saved choice, else recommendation.
    QString chosen = m_ctx.profiles().active() ? m_ctx.profiles().active()->optimization() : QString();
    if (!Optimizer::profile(chosen)) chosen = QStringLiteral("balanced");
    for (auto* b : m_profiles->buttons())
        if (b->property("profileId").toString() == chosen) b->setChecked(true);
    refreshHardware();
    refreshPreview();
    refreshVideo();
}

void PerformancePage::onShown()
{
    if (!m_ctx.hardwareReady()) m_ctx.loadHardware();
    m_ctx.monitor().start(1000);
    m_procTimer->start();
    refreshProcesses();
    refreshPreview();
}

void PerformancePage::hideEvent(QHideEvent* e)
{
    m_ctx.monitor().stop();
    m_procTimer->stop();
    Page::hideEvent(e);
}

QString PerformancePage::selectedProfile() const
{
    auto* b = m_profiles->checkedButton();
    return b ? b->property("profileId").toString() : QStringLiteral("balanced");
}

void PerformancePage::refreshHardware()
{
    if (!m_ctx.hardwareReady()) return;
    const HardwareInfo& h = m_ctx.hardware();
    QString drives;
    for (const DriveInfo& d : h.drives) drives += QStringLiteral("%1 %2  ").arg(d.root, d.type);
    QString dotaDrive;
    if (m_ctx.install().found) dotaDrive = HardwareInfo::storageTypeFor(m_ctx.install().installDir);
    m_hw->setText(QStringLiteral("<b>CPU</b> %1 · %2 %3<br><b>GPU</b> %4%5<br><b>RAM</b> %6 GB<br><b>OS</b> %7<br>"
                                 "<b>%8</b> %9×%10 @ %11 Hz<br><b>%12</b> %13%14")
                      .arg(h.cpuName.toHtmlEscaped()).arg(h.cpuCores).arg(T("threads"))
                      .arg(h.gpuName.isEmpty() ? T("unknown") : h.gpuName.toHtmlEscaped())
                      .arg(h.gpuVramMB ? QStringLiteral(" · %1 GB").arg(h.gpuVramMB / 1024.0, 0, 'f', 1) : QString())
                      .arg(h.ramMB / 1024.0, 0, 'f', 1).arg(h.osName.toHtmlEscaped()).arg(T("Display"))
                      .arg(h.screenWidth).arg(h.screenHeight).arg(h.refreshRate, 0, 'f', 0).arg(T("Storage"))
                      .arg(drives.toHtmlEscaped())
                      .arg(dotaDrive.isEmpty() ? QString() : QStringLiteral("<br>") + T("Dota 2 is on: %1").arg(dotaDrive)));
    const QString rec = Optimizer::recommendedProfile(int(h.tier()));
    const OptimizerProfile* rp = Optimizer::profile(rec);
    QString text = QStringLiteral("<span style='color:#d8b25e'>★</span> ") +
                   T("Recommended for this %1 PC: <b>%2</b>").arg(h.tierLabel().toLower(), T(rp->name));
    if (dotaDrive == QLatin1String("HDD"))
        text += QStringLiteral("<br><span style='color:#f5a524'>") +
                T("Dota 2 is installed on a hard drive. Moving it to an SSD (Steam → Storage → Move) shortens loading "
                  "and reduces stutter more than any config change.") + QStringLiteral("</span>");
    if (h.ramMB > 0 && h.ramMB < 7500)
        text += QStringLiteral("<br><span style='color:#f5a524'>") +
                T("Less than 8 GB RAM: close browsers and launchers while playing.") + QStringLiteral("</span>");
    m_recommend->setText(text);

    // Resolutions not larger than the screen.
    m_resolution->clear();
    m_resolution->addItem(T("Keep current"), QSize());
    const QList<QSize> common{{3840, 2160}, {2560, 1440}, {2560, 1080}, {1920, 1080}, {1680, 1050}, {1600, 900},
                              {1440, 900}, {1366, 768}, {1280, 720}};
    for (const QSize& s : common)
        if (s.width() <= h.screenWidth && s.height() <= h.screenHeight)
            m_resolution->addItem(QStringLiteral("%1 × %2").arg(s.width()).arg(s.height()), s);
}

void PerformancePage::refreshPreview()
{
    const OptimizerProfile* p = Optimizer::profile(selectedProfile());
    if (!p) return;
    m_profileSummary->setText(T(p->summary));
    Optimizer o(m_ctx.install());
    const QVector<SettingChange> changes = o.preview(*p);
    m_changes->setRowCount(int(changes.size()));
    for (int r = 0; r < changes.size(); ++r) {
        const SettingChange& c = changes[r];
        auto item = [](const QString& t) { return new QTableWidgetItem(t); };
        m_changes->setItem(r, 0, item(c.setting.key));
        m_changes->setItem(r, 1, item(targetLabel(c.setting.target)));
        m_changes->setItem(r, 2, item(c.current.isEmpty() ? (c.note.isEmpty() ? QStringLiteral("—") : c.note) : c.current));
        auto* nv = item(c.setting.value.isEmpty() ? T("(flag)") : c.setting.value);
        if (!c.applicable) nv->setForeground(QColor(0x8b, 0x93, 0xa7));
        else if (c.current != c.setting.value && c.setting.target != SettingTarget::LaunchOption)
            nv->setForeground(QColor(0xff, 0x8a, 0x3d));
        m_changes->setItem(r, 3, nv);
        m_changes->setItem(r, 4, item(T(c.setting.why) + (c.applicable ? QString() : QStringLiteral(" (") + c.note + QLatin1Char(')'))));
    }
    m_changes->resizeRowsToContents();
    m_launch->setText(Optimizer::launchOptionsFor(*p));
    if (!m_ctx.install().found)
        m_status->setText(T("Dota 2 was not found, so current values cannot be read and Apply is unavailable."));
}

void PerformancePage::refreshProcesses()
{
    const auto procs = SystemMonitor::processes();
    const int n = std::min<int>(12, int(procs.size()));
    m_procs->setRowCount(n);
    for (int i = 0; i < n; ++i) {
        m_procs->setItem(i, 0, new QTableWidgetItem(procs[i].name));
        m_procs->setItem(i, 1, new QTableWidgetItem(QStringLiteral("%1 MB").arg(procs[i].memoryMB)));
        m_procs->setItem(i, 2, new QTableWidgetItem(QString::number(procs[i].pid)));
    }
    m_procs->resizeColumnToContents(0);
}

void PerformancePage::refreshVideo()
{
    Optimizer o(m_ctx.install());
    const auto kv = o.currentVideoSettings();
    m_video->setRowCount(int(kv.size()));
    for (int i = 0; i < kv.size(); ++i) {
        m_video->setItem(i, 0, new QTableWidgetItem(kv[i].first));
        m_video->setItem(i, 1, new QTableWidgetItem(kv[i].second));
    }
    m_video->resizeColumnToContents(0);
}

void PerformancePage::apply()
{
    const OptimizerProfile* p = Optimizer::profile(selectedProfile());
    if (!p) return;
    if (QMessageBox::question(this, T("Apply profile"),
                              T("Apply \"%1\"? Your current autoexec.cfg and video.txt are backed up first and can be "
                                "restored at any time.").arg(T(p->name))) != QMessageBox::Yes)
        return;
    Optimizer o(m_ctx.install());
    const QSize res = m_resolution->currentData().toSize();
    const ApplyResult r = o.apply(*p, m_ctx.backups(), DotaLocator::isGameRunning(), res.isValid() ? &res : nullptr);
    if (!r.ok) {
        QMessageBox::warning(this, T("Could not apply"), r.error);
        return;
    }
    m_status->setText(T("Applied: %1 settings written, %2 skipped (not present in video.txt). Backup #%3 created. "
                        "Paste the launch options into Steam to finish.").arg(r.written).arg(r.skipped).arg(r.backupId.value_or(0)));
    refreshPreview();
    refreshVideo();
}

} // namespace d2cm
