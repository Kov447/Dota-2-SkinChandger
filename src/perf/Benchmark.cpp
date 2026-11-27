#include "Benchmark.h"
#include "core/AppPaths.h"
#include "core/Database.h"
#include "core/FileUtil.h"
#include "core/I18n.h"

#include <QFile>
#include <QProcess>
#include <QSqlQuery>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace d2cm {

namespace {
constexpr int kMaxStoredSamples = 6000;

double percentile(QVector<double> sorted, double p)
{
    if (sorted.isEmpty()) return 0;
    const double idx = p * (sorted.size() - 1);
    const int lo = int(std::floor(idx));
    const int hi = int(std::ceil(idx));
    return sorted[lo] + (sorted[hi] - sorted[lo]) * (idx - lo);
}

QByteArray packSamples(const QVector<double>& ft)
{
    // Downsample by taking the max of each bucket so spikes stay visible.
    QVector<float> out;
    const int n = int(ft.size());
    const int bucket = std::max(1, (n + kMaxStoredSamples - 1) / kMaxStoredSamples);
    for (int i = 0; i < n; i += bucket) {
        double m = 0;
        for (int k = i; k < std::min(n, i + bucket); ++k) m = std::max(m, ft[k]);
        out << float(m);
    }
    QByteArray b(out.size() * 4, Qt::Uninitialized);
    for (int i = 0; i < out.size(); ++i) qToLittleEndian<float>(out[i], b.data() + i * 4);
    return b;
}

QVector<float> unpackSamples(const QByteArray& b)
{
    QVector<float> out(b.size() / 4);
    for (int i = 0; i < out.size(); ++i) out[i] = qFromLittleEndian<float>(b.constData() + i * 4);
    return out;
}

QList<QByteArray> splitCsv(const QByteArray& line)
{
    QList<QByteArray> out;
    QByteArray cur;
    bool q = false;
    for (char c : line) {
        if (c == '"') q = !q;
        else if (c == ',' && !q) { out << cur.trimmed(); cur.clear(); }
        else cur += c;
    }
    out << cur.trimmed();
    return out;
}
} // namespace

BenchmarkStats BenchmarkStats::compute(const QVector<double>& ft)
{
    BenchmarkStats s;
    QVector<double> v;
    v.reserve(ft.size());
    for (double x : ft)
        if (x > 0 && x < 5000 && std::isfinite(x)) v << x;   // drop invalid / >5 s stalls
    if (v.isEmpty()) return s;
    s.frames = int(v.size());
    const double sum = std::accumulate(v.begin(), v.end(), 0.0);
    s.durationS = sum / 1000.0;
    s.avgFrameMs = sum / v.size();
    s.avgFps = 1000.0 / s.avgFrameMs;
    QVector<double> sorted = v;
    std::sort(sorted.begin(), sorted.end());
    s.minFps = 1000.0 / sorted.last();
    s.maxFps = 1000.0 / sorted.first();
    s.p99FrameMs = percentile(sorted, 0.99);
    s.p1Low = 1000.0 / s.p99FrameMs;
    s.p01Low = 1000.0 / percentile(sorted, 0.999);
    double var = 0;
    for (double x : v) var += (x - s.avgFrameMs) * (x - s.avgFrameMs);
    s.stdevFrameMs = std::sqrt(var / v.size());
    return s;
}

Benchmark::Benchmark(Database& db, QObject* parent) : QObject(parent), m_db(db) {}
Benchmark::~Benchmark() { cancelCapture(); }

double Benchmark::deltaPercent(double before, double after)
{
    return before == 0 ? 0 : (after - before) / before * 100.0;
}

QVector<double> Benchmark::parseFrameTimes(const QByteArray& csv, const QString& processFilter, QString* error)
{
    QVector<double> out;
    QList<QByteArray> lines = csv.split('\n');
    // Skip comment / empty lines at the top.
    while (!lines.isEmpty() && (lines.first().trimmed().isEmpty() || lines.first().startsWith("//")))
        lines.removeFirst();
    if (lines.isEmpty()) {
        if (error) *error = T("The file is empty.");
        return out;
    }
    const QList<QByteArray> header = splitCsv(lines.first().trimmed());
    int col = -1, appCol = -1;
    for (int i = 0; i < header.size(); ++i) {
        const QByteArray h = header[i].toLower();
        if (col < 0 && (h == "msbetweenpresents" || h == "frametime" || h == "ms between presents" || h == "frametime(ms)"))
            col = i;
        if (h == "application" || h == "processname") appCol = i;
    }
    bool ok = false;
    if (col < 0) {
        // Plain list of numbers?
        lines.first().trimmed().toDouble(&ok);
        if (!ok) {
            if (error) *error = T("No frame-time column found (expected MsBetweenPresents or FrameTime).");
            return out;
        }
        for (const QByteArray& l : lines) {
            const double v = l.trimmed().toDouble(&ok);
            if (ok) out << v;
        }
        return out;
    }
    const QByteArray filter = processFilter.toLower().toUtf8();
    for (int i = 1; i < lines.size(); ++i) {
        const QList<QByteArray> f = splitCsv(lines[i].trimmed());
        if (f.size() <= col) continue;
        if (!filter.isEmpty() && appCol >= 0 && appCol < f.size() && f[appCol].toLower() != filter) continue;
        const double v = f[col].toDouble(&ok);
        if (ok) out << v;
    }
    if (out.isEmpty() && error) *error = T("No frames found for the selected process.");
    return out;
}

std::optional<int> Benchmark::save(const QString& label, const QString& profile, const QString& source,
                                   const QVector<double>& ft, QString* error)
{
    const BenchmarkStats s = BenchmarkStats::compute(ft);
    if (s.frames < 30) {
        if (error) *error = T("Not enough frames to compute reliable statistics (at least 30 needed).");
        return std::nullopt;
    }
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral(
        "INSERT INTO benchmarks(created_at, label, profile, source, frames, duration_s, avg_fps, min_fps, max_fps, "
        "p1_low, p01_low, avg_ft, p99_ft, stdev_ft, samples) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    for (const QVariant& v : QVariantList{QDateTime::currentDateTime().toString(Qt::ISODate), label, profile, source,
                                          s.frames, s.durationS, s.avgFps, s.minFps, s.maxFps, s.p1Low, s.p01Low,
                                          s.avgFrameMs, s.p99FrameMs, s.stdevFrameMs, packSamples(ft)})
        q.addBindValue(v);
    if (!q.exec()) {
        if (error) *error = T("Could not save the benchmark.");
        return std::nullopt;
    }
    const int id = q.lastInsertId().toInt();
    Q_EMIT historyChanged();
    return id;
}

static BenchmarkRun runFromQuery(const QSqlQuery& q)
{
    BenchmarkRun r;
    r.id = q.value(0).toInt();
    r.created = QDateTime::fromString(q.value(1).toString(), Qt::ISODate);
    r.label = q.value(2).toString();
    r.profile = q.value(3).toString();
    r.source = q.value(4).toString();
    r.stats.frames = q.value(5).toInt();
    r.stats.durationS = q.value(6).toDouble();
    r.stats.avgFps = q.value(7).toDouble();
    r.stats.minFps = q.value(8).toDouble();
    r.stats.maxFps = q.value(9).toDouble();
    r.stats.p1Low = q.value(10).toDouble();
    r.stats.p01Low = q.value(11).toDouble();
    r.stats.avgFrameMs = q.value(12).toDouble();
    r.stats.p99FrameMs = q.value(13).toDouble();
    r.stats.stdevFrameMs = q.value(14).toDouble();
    r.samples = unpackSamples(q.value(15).toByteArray());
    return r;
}

static const char* kCols =
    "SELECT id, created_at, label, profile, source, frames, duration_s, avg_fps, min_fps, max_fps, p1_low, p01_low, "
    "avg_ft, p99_ft, stdev_ft, samples FROM benchmarks ";

QVector<BenchmarkRun> Benchmark::history() const
{
    QVector<BenchmarkRun> out;
    QSqlQuery q(m_db.db());
    q.exec(QString::fromLatin1(kCols) + QStringLiteral("ORDER BY id DESC"));
    while (q.next()) out << runFromQuery(q);
    return out;
}

std::optional<BenchmarkRun> Benchmark::get(int id) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QString::fromLatin1(kCols) + QStringLiteral("WHERE id=?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) return runFromQuery(q);
    return std::nullopt;
}

std::optional<BenchmarkRun> Benchmark::latest() const
{
    QSqlQuery q(m_db.db());
    q.exec(QString::fromLatin1(kCols) + QStringLiteral("ORDER BY id DESC LIMIT 1"));
    if (q.next()) return runFromQuery(q);
    return std::nullopt;
}

bool Benchmark::remove(int id)
{
    const bool ok = m_db.exec(QStringLiteral("DELETE FROM benchmarks WHERE id=?"), {id});
    if (ok) Q_EMIT historyChanged();
    return ok;
}

bool Benchmark::isCapturing() const { return m_proc && m_proc->state() != QProcess::NotRunning; }

void Benchmark::cancelCapture()
{
    if (!m_proc) return;
    m_proc->disconnect(this);
    if (m_proc->state() != QProcess::NotRunning) {
        m_proc->kill();
        m_proc->waitForFinished(2000);
    }
    m_proc->deleteLater();
    m_proc = nullptr;
}

bool Benchmark::startCapture(const QString& exe, int seconds, const QString& label, const QString& profile,
                             QString* error)
{
    if (isCapturing()) {
        if (error) *error = T("A capture is already running.");
        return false;
    }
    if (exe.isEmpty() || !QFile::exists(exe)) {
        if (error) *error = T("PresentMon was not found. Download it from github.com/GameTechDev/PresentMon and select "
                              "the executable in Settings.");
        return false;
    }
    m_captureExe = exe;
    m_captureSeconds = std::clamp(seconds, 5, 600);
    m_captureLabel = label;
    m_captureProfile = profile;
    m_captureFile = AppPaths::exports() + QStringLiteral("/capture-%1.csv")
                                              .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    m_triedLegacyArgs = false;
    launch(false);
    return true;
}

void Benchmark::launch(bool legacy)
{
    cancelCapture();
    m_proc = new QProcess(this);
    QStringList args;
    const QString n = QString::number(m_captureSeconds);
    if (legacy) {
        // PresentMon 1.x syntax
        args << QStringLiteral("-process_name") << QStringLiteral("dota2.exe") << QStringLiteral("-output_file")
             << m_captureFile << QStringLiteral("-timed") << n << QStringLiteral("-terminate_after_timed")
             << QStringLiteral("-stop_existing_session") << QStringLiteral("-no_top");
    } else {
        // PresentMon 2.x syntax
        args << QStringLiteral("--process_name") << QStringLiteral("dota2.exe") << QStringLiteral("--output_file")
             << m_captureFile << QStringLiteral("--timed") << n << QStringLiteral("--terminate_after_timed")
             << QStringLiteral("--stop_existing_session") << QStringLiteral("--no_console_stats")
             << QStringLiteral("--v1_metrics");
    }
    connect(m_proc, &QProcess::finished, this, [this, legacy](int code, QProcess::ExitStatus) {
        const QByteArray stderrText = m_proc ? m_proc->readAllStandardError() : QByteArray();
        if (!QFile::exists(m_captureFile)) {
            if (!legacy && !m_triedLegacyArgs) {
                m_triedLegacyArgs = true;
                launch(true);
                return;
            }
            Q_EMIT captureFailed(T("PresentMon did not produce a capture (exit code %1). It needs administrator "
                                   "rights or membership in the 'Performance Log Users' group, and Dota 2 must be "
                                   "running.").arg(code) +
                                 (stderrText.isEmpty() ? QString() : QStringLiteral("\n") + QString::fromLocal8Bit(stderrText)));
            return;
        }
        QString err;
        const QVector<double> ft = parseFrameTimes(FileUtil::readFile(m_captureFile), QStringLiteral("dota2.exe"), &err);
        const auto id = save(m_captureLabel, m_captureProfile, QStringLiteral("presentmon"), ft, &err);
        if (id) Q_EMIT captureFinished(*id);
        else Q_EMIT captureFailed(err);
    });
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) Q_EMIT captureFailed(T("PresentMon could not be started."));
    });
    m_proc->start(m_captureExe, args);
}

} // namespace d2cm
