#include "BenchmarkPage.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/MainWindow.h"
#include "ui/widgets/Card.h"
#include "ui/widgets/LineChart.h"

#include <QComboBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace d2cm {

BenchmarkPage::BenchmarkPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("Benchmark"),
                                  T("Measure real frame times before and after a change to see whether it actually helped."));

    // Capture
    auto* cap = new Card(T("Record a benchmark"), this);
    cap->body()->addWidget(Ui::muted(
        T("Frame times are captured with PresentMon, Intel's open-source frame monitor. It reads Windows' graphics "
          "event tracing and does not inject into or modify the game. Start Dota 2, load into a match, replay or the "
          "demo hero mode, then start recording. Repeat the same scene for each comparison."), cap));
    auto* r1 = new QHBoxLayout();
    m_pmStatus = new QLabel(cap);
    r1->addWidget(m_pmStatus, 1);
    auto* pmBtn = new QPushButton(T("Select PresentMon…"), cap);
    connect(pmBtn, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, T("Select PresentMon executable"), QString(), T("Programs (*.exe);;All files (*)"));
        if (!f.isEmpty()) {
            m_ctx.settings().setValue(SettingsStore::kPresentMonPath, f);
            onShown();
        }
    });
    r1->addWidget(pmBtn);
    cap->body()->addLayout(r1);
    auto* r2 = new QHBoxLayout();
    r2->addWidget(new QLabel(T("Duration"), cap));
    m_seconds = new QSpinBox(cap);
    m_seconds->setRange(10, 600);
    m_seconds->setValue(60);
    m_seconds->setSuffix(T(" s"));
    r2->addWidget(m_seconds);
    r2->addWidget(new QLabel(T("Label"), cap));
    m_label = new QLineEdit(cap);
    m_label->setPlaceholderText(T("e.g. Before optimization"));
    r2->addWidget(m_label, 1);
    m_start = Ui::primary(T("Start recording"), cap);
    m_start->setIcon(Icons::icon(QStringLiteral("play"), Qt::white, 16));
    connect(m_start, &QPushButton::clicked, this, &BenchmarkPage::startCapture);
    r2->addWidget(m_start);
    m_cancel = new QPushButton(T("Cancel"), cap);
    m_cancel->setEnabled(false);
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_ctx.benchmark().cancelCapture();
        m_countdown->stop();
        m_start->setEnabled(true);
        m_cancel->setEnabled(false);
        m_captureStatus->setText(T("Capture cancelled."));
    });
    r2->addWidget(m_cancel);
    auto* imp = new QPushButton(T("Import CSV…"), cap);
    imp->setToolTip(T("Import frame times recorded with PresentMon, CapFrameX or a compatible tool."));
    connect(imp, &QPushButton::clicked, this, &BenchmarkPage::importCsv);
    r2->addWidget(imp);
    cap->body()->addLayout(r2);
    m_captureStatus = Ui::hint(QString(), cap);
    cap->body()->addWidget(m_captureStatus);
    l->addWidget(cap);

    m_countdown = new QTimer(this);
    m_countdown->setInterval(1000);
    connect(m_countdown, &QTimer::timeout, this, [this] {
        m_remaining = std::max(0, m_remaining - 1);
        m_captureStatus->setText(m_remaining > 0 ? T("Recording… %1 s left").arg(m_remaining) : T("Processing capture…"));
    });
    connect(&m_ctx.benchmark(), &Benchmark::captureFinished, this, [this](int id) {
        m_countdown->stop();
        m_start->setEnabled(true);
        m_cancel->setEnabled(false);
        m_captureStatus->setText(T("Capture saved."));
        reload();
        showRun(id);
    });
    connect(&m_ctx.benchmark(), &Benchmark::captureFailed, this, [this](const QString& err) {
        m_countdown->stop();
        m_start->setEnabled(true);
        m_cancel->setEnabled(false);
        m_captureStatus->setText(QString());
        QMessageBox::warning(this, T("Capture failed"), err);
    });

    // Stats
    auto* tiles = new QGridLayout();
    tiles->setSpacing(12);
    m_avg = new StatTile(T("Average FPS"), QStringLiteral("—"), this);
    m_p1 = new StatTile(T("1% low FPS"), QStringLiteral("—"), this);
    m_p01 = new StatTile(T("0.1% low FPS"), QStringLiteral("—"), this);
    m_min = new StatTile(T("Minimum FPS"), QStringLiteral("—"), this);
    m_ft = new StatTile(T("Avg frame time"), QStringLiteral("—"), this);
    m_sd = new StatTile(T("Frame-time deviation"), QStringLiteral("—"), this);
    m_sd->setCaption(T("Lower = smoother"));
    const QList<StatTile*> list{m_avg, m_p1, m_p01, m_min, m_ft, m_sd};
    for (int i = 0; i < list.size(); ++i) tiles->addWidget(list[i], 0, i);
    l->addLayout(tiles);

    auto* ftCard = new Card(T("Frame times of the selected run"), this);
    m_frameChart = new LineChart(ftCard);
    m_frameChart->setUnit(T(" ms"));
    m_frameChart->setEmptyText(T("Record or import a benchmark to see its frame-time graph."));
    m_frameChart->setSeries({{T("Frame time"), QColor(0xff, 0x8a, 0x3d), {}, true}});
    m_frameChart->setMinimumHeight(220);
    ftCard->body()->addWidget(m_frameChart);
    l->addWidget(ftCard);

    // Compare
    auto* cmp = new Card(T("Before / after comparison"), this);
    auto* cr = new QHBoxLayout();
    cr->addWidget(new QLabel(T("Baseline"), cmp));
    m_base = new QComboBox(cmp);
    cr->addWidget(m_base, 1);
    cr->addWidget(new QLabel(T("Compared run"), cmp));
    m_cmp = new QComboBox(cmp);
    cr->addWidget(m_cmp, 1);
    cmp->body()->addLayout(cr);
    m_compare = new QTableWidget(0, 4, cmp);
    m_compare->setHorizontalHeaderLabels({T("Metric"), T("Baseline"), T("Compared"), T("Change")});
    m_compare->verticalHeader()->hide();
    m_compare->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_compare->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_compare->setMinimumHeight(240);
    cmp->body()->addWidget(m_compare);
    m_verdict = Ui::muted(QString(), cmp);
    cmp->body()->addWidget(m_verdict);
    connect(m_base, &QComboBox::currentIndexChanged, this, &BenchmarkPage::updateComparison);
    connect(m_cmp, &QComboBox::currentIndexChanged, this, &BenchmarkPage::updateComparison);
    l->addWidget(cmp);

    // History
    auto* hist = new Card(T("History"), this);
    m_history = new LineChart(hist);
    m_history->setEmptyText(T("At least two runs are needed for a history graph."));
    m_history->setSeries({{T("Average FPS"), QColor(0xf0, 0x4a, 0x3c), {}, true},
                          {T("1% low"), QColor(0x5b, 0x9c, 0xff), {}, false}});
    m_history->setMinimumHeight(200);
    hist->body()->addWidget(m_history);
    m_table = new QTableWidget(0, 8, hist);
    m_table->setHorizontalHeaderLabels({T("Date"), T("Label"), T("Profile"), T("Avg FPS"), T("1% low"), T("0.1% low"),
                                        T("Deviation"), T("Source")});
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->setMinimumHeight(220);
    hist->body()->addWidget(m_table);
    auto* hb = new QHBoxLayout();
    hb->addStretch();
    auto* del = new QPushButton(T("Delete selected"), hist);
    del->setObjectName(QStringLiteral("DangerButton"));
    connect(del, &QPushButton::clicked, this, [this] {
        const int row = m_table->currentRow();
        if (row < 0) return;
        const int id = m_table->item(row, 0)->data(Qt::UserRole).toInt();
        if (QMessageBox::question(this, T("Delete run"), T("Delete this benchmark run?")) == QMessageBox::Yes) {
            m_ctx.benchmark().remove(id);
            reload();
        }
    });
    hb->addWidget(del);
    hist->body()->addLayout(hb);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = m_table->currentRow();
        if (row >= 0) showRun(m_table->item(row, 0)->data(Qt::UserRole).toInt());
    });
    l->addWidget(hist);
    reload();
}

void BenchmarkPage::onShown()
{
    const QString pm = m_ctx.settings().string(SettingsStore::kPresentMonPath);
    if (!pm.isEmpty() && QFile::exists(pm))
        m_pmStatus->setText(QStringLiteral("<span style='color:#3ecf8e'>●</span> ") + T("PresentMon: %1").arg(pm.toHtmlEscaped()));
    else
        m_pmStatus->setText(QStringLiteral("<span style='color:#f5a524'>●</span> ") +
                            T("PresentMon not configured. Download it from <a style='color:#ff8a3d' "
                              "href='https://github.com/GameTechDev/PresentMon/releases'>github.com/GameTechDev/PresentMon</a>."));
    m_pmStatus->setOpenExternalLinks(true);
}

void BenchmarkPage::startCapture()
{
    if (!DotaLocator::isGameRunning()) {
        QMessageBox::information(this, T("Start Dota 2 first"), T("Dota 2 is not running. Start the game and load the scene you want to measure."));
        return;
    }
    QString label = m_label->text().trimmed();
    if (label.isEmpty()) label = T("Run %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("dd.MM HH:mm")));
    const auto prof = m_ctx.profiles().active();
    QString err;
    if (!m_ctx.benchmark().startCapture(m_ctx.settings().string(SettingsStore::kPresentMonPath), m_seconds->value(), label,
                                        prof ? prof->name : QString(), &err)) {
        QMessageBox::warning(this, T("Cannot start"), err);
        return;
    }
    m_remaining = m_seconds->value();
    m_start->setEnabled(false);
    m_cancel->setEnabled(true);
    m_captureStatus->setText(T("Recording… %1 s left").arg(m_remaining));
    m_countdown->start();
}

void BenchmarkPage::importCsv()
{
    const QString f = QFileDialog::getOpenFileName(this, T("Import frame-time CSV"), QString(), T("CSV files (*.csv);;All files (*)"));
    if (f.isEmpty()) return;
    QString err;
    const QVector<double> ft = Benchmark::parseFrameTimes(FileUtil::readFile(f), QStringLiteral("dota2.exe"), &err);
    QVector<double> use = ft;
    if (use.isEmpty()) use = Benchmark::parseFrameTimes(FileUtil::readFile(f), QString(), &err);   // no process column match
    if (use.isEmpty()) {
        QMessageBox::warning(this, T("Import failed"), err);
        return;
    }
    bool ok = false;
    const QString label = QInputDialog::getText(this, T("Label"), T("Label for this run:"), QLineEdit::Normal,
                                                QFileInfo(f).completeBaseName(), &ok);
    if (!ok) return;
    const auto prof = m_ctx.profiles().active();
    const auto id = m_ctx.benchmark().save(label, prof ? prof->name : QString(), QStringLiteral("csv-import"), use, &err);
    if (!id) {
        QMessageBox::warning(this, T("Import failed"), err);
        return;
    }
    reload();
    showRun(*id);
}

void BenchmarkPage::reload()
{
    const auto runs = m_ctx.benchmark().history();
    m_table->setRowCount(int(runs.size()));
    m_base->blockSignals(true);
    m_cmp->blockSignals(true);
    m_base->clear();
    m_cmp->clear();
    for (int i = 0; i < runs.size(); ++i) {
        const BenchmarkRun& r = runs[i];
        auto* d = new QTableWidgetItem(r.created.toString(QStringLiteral("dd.MM.yyyy HH:mm")));
        d->setData(Qt::UserRole, r.id);
        m_table->setItem(i, 0, d);
        m_table->setItem(i, 1, new QTableWidgetItem(r.label));
        m_table->setItem(i, 2, new QTableWidgetItem(r.profile));
        m_table->setItem(i, 3, new QTableWidgetItem(QString::number(r.stats.avgFps, 'f', 1)));
        m_table->setItem(i, 4, new QTableWidgetItem(QString::number(r.stats.p1Low, 'f', 1)));
        m_table->setItem(i, 5, new QTableWidgetItem(QString::number(r.stats.p01Low, 'f', 1)));
        m_table->setItem(i, 6, new QTableWidgetItem(QStringLiteral("%1 ms").arg(r.stats.stdevFrameMs, 0, 'f', 2)));
        m_table->setItem(i, 7, new QTableWidgetItem(r.source));
        const QString name = QStringLiteral("%1 · %2").arg(r.label, r.created.toString(QStringLiteral("dd.MM HH:mm")));
        m_base->addItem(name, r.id);
        m_cmp->addItem(name, r.id);
    }
    if (runs.size() >= 2) {
        m_base->setCurrentIndex(1);   // older run as baseline
        m_cmp->setCurrentIndex(0);
    }
    m_base->blockSignals(false);
    m_cmp->blockSignals(false);

    QVector<double> avg, low;
    QStringList labels;
    for (int i = int(runs.size()) - 1; i >= 0; --i) {
        avg << runs[i].stats.avgFps;
        low << runs[i].stats.p1Low;
        labels << runs[i].created.toString(QStringLiteral("dd.MM"));
    }
    m_history->setSeriesValues(0, avg);
    m_history->setSeriesValues(1, low);
    m_history->setXLabels(labels);
    if (!runs.isEmpty()) showRun(runs.first().id);
    updateComparison();
}

void BenchmarkPage::showRun(int id)
{
    const auto r = m_ctx.benchmark().get(id);
    if (!r) return;
    const BenchmarkStats& s = r->stats;
    m_avg->setValue(QString::number(s.avgFps, 'f', 1));
    m_avg->setCaption(T("%1 frames · %2 s").arg(s.frames).arg(s.durationS, 0, 'f', 0));
    m_p1->setValue(QString::number(s.p1Low, 'f', 1));
    m_p01->setValue(QString::number(s.p01Low, 'f', 1));
    m_min->setValue(QString::number(s.minFps, 'f', 1));
    m_ft->setValue(QStringLiteral("%1 ms").arg(s.avgFrameMs, 0, 'f', 2));
    m_sd->setValue(QStringLiteral("%1 ms").arg(s.stdevFrameMs, 0, 'f', 2));
    QVector<double> v;
    v.reserve(r->samples.size());
    for (float f : r->samples) v << f;
    m_frameChart->setSeriesValues(0, v);
}

void BenchmarkPage::updateComparison()
{
    m_compare->setRowCount(0);
    m_verdict->clear();
    if (m_base->count() < 2) {
        m_verdict->setText(T("Record at least two runs of the same scene (e.g. before and after applying a profile) to compare them."));
        return;
    }
    const auto a = m_ctx.benchmark().get(m_base->currentData().toInt());
    const auto b = m_ctx.benchmark().get(m_cmp->currentData().toInt());
    if (!a || !b) return;
    struct Row { QString name; double x, y; bool higherBetter; QString unit; };
    const QVector<Row> rows{
        {T("Average FPS"), a->stats.avgFps, b->stats.avgFps, true, QString()},
        {T("1% low FPS"), a->stats.p1Low, b->stats.p1Low, true, QString()},
        {T("0.1% low FPS"), a->stats.p01Low, b->stats.p01Low, true, QString()},
        {T("Minimum FPS"), a->stats.minFps, b->stats.minFps, true, QString()},
        {T("Avg frame time"), a->stats.avgFrameMs, b->stats.avgFrameMs, false, T(" ms")},
        {T("99th percentile frame time"), a->stats.p99FrameMs, b->stats.p99FrameMs, false, T(" ms")},
        {T("Frame-time deviation"), a->stats.stdevFrameMs, b->stats.stdevFrameMs, false, T(" ms")},
    };
    m_compare->setRowCount(int(rows.size()));
    for (int i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        const double d = Benchmark::deltaPercent(r.x, r.y);
        m_compare->setItem(i, 0, new QTableWidgetItem(r.name));
        m_compare->setItem(i, 1, new QTableWidgetItem(QString::number(r.x, 'f', 2) + r.unit));
        m_compare->setItem(i, 2, new QTableWidgetItem(QString::number(r.y, 'f', 2) + r.unit));
        auto* c = new QTableWidgetItem(QStringLiteral("%1%2%").arg(d >= 0 ? QStringLiteral("+") : QString()).arg(d, 0, 'f', 1));
        const bool good = r.higherBetter ? d > 0 : d < 0;
        if (std::abs(d) >= 3.0) c->setForeground(good ? QColor(0x3e, 0xcf, 0x8e) : QColor(0xf4, 0x3f, 0x5e));
        m_compare->setItem(i, 3, c);
    }
    const double avgD = Benchmark::deltaPercent(a->stats.avgFps, b->stats.avgFps);
    const double lowD = Benchmark::deltaPercent(a->stats.p1Low, b->stats.p1Low);
    QString verdict;
    if (std::abs(avgD) < 3.0 && std::abs(lowD) < 3.0)
        verdict = T("The difference is within ±3%, which is typical run-to-run variance. No meaningful change.");
    else if (avgD > 0 && lowD >= -3.0)
        verdict = T("The compared run is faster: %1% average FPS, %2% 1% lows.").arg(avgD, 0, 'f', 1).arg(lowD, 0, 'f', 1);
    else if (avgD < 0 && lowD <= 3.0)
        verdict = T("The compared run is slower. Consider restoring the previous settings.");
    else
        verdict = T("Mixed result: average FPS and 1% lows moved in different directions.");
    if (std::abs(a->stats.durationS - b->stats.durationS) > 0.3 * std::max(a->stats.durationS, b->stats.durationS))
        verdict += QStringLiteral(" ") + T("Note: the runs have very different lengths, so the comparison is less reliable.");
    m_verdict->setText(verdict);
}

} // namespace d2cm
