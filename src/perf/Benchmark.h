#pragma once
#include <QDateTime>
#include <QObject>
#include <QVector>
#include <optional>

class QProcess;

namespace d2cm {
class Database;

/// Statistics computed from real frame-time samples.
struct BenchmarkStats {
    int frames = 0;
    double durationS = 0;
    double avgFps = 0;
    double minFps = 0;     ///< from the single slowest frame
    double maxFps = 0;
    double p1Low = 0;      ///< FPS at the 99th percentile frame time
    double p01Low = 0;     ///< FPS at the 99.9th percentile frame time
    double avgFrameMs = 0;
    double p99FrameMs = 0;
    double stdevFrameMs = 0;  ///< frame-time consistency (lower is smoother)

    static BenchmarkStats compute(const QVector<double>& frameTimesMs);
};

struct BenchmarkRun {
    int id = 0;
    QDateTime created;
    QString label;
    QString profile;
    QString source;           ///< "presentmon", "csv-import"
    BenchmarkStats stats;
    QVector<float> samples;   ///< frame times (ms), downsampled for graphs
};

/// Frame-time capture and analysis.
///
/// Measurements come from PresentMon (Intel's open-source, ETW-based
/// frame monitor; it does not inject into the game) or from imported CSV
/// files produced by PresentMon / CapFrameX / similar tools. The app never
/// generates or estimates numbers it did not measure.
class Benchmark : public QObject {
    Q_OBJECT
public:
    explicit Benchmark(Database& db, QObject* parent = nullptr);
    ~Benchmark() override;

    /// Parses a frame-time CSV. Recognises MsBetweenPresents, FrameTime,
    /// msBetweenPresents columns, or one number per line. Rows can be filtered
    /// by the Application/ProcessName column.
    static QVector<double> parseFrameTimes(const QByteArray& csv, const QString& processFilter = {},
                                           QString* error = nullptr);

    std::optional<int> save(const QString& label, const QString& profile, const QString& source,
                            const QVector<double>& frameTimesMs, QString* error = nullptr);
    QVector<BenchmarkRun> history() const;
    std::optional<BenchmarkRun> get(int id) const;
    std::optional<BenchmarkRun> latest() const;
    bool remove(int id);

    /// Starts a PresentMon capture of dota2.exe for @p seconds.
    bool startCapture(const QString& presentMonExe, int seconds, const QString& label, const QString& profile,
                      QString* error = nullptr);
    bool isCapturing() const;
    void cancelCapture();

    /// Percentage difference helper: (after - before) / before * 100.
    static double deltaPercent(double before, double after);

Q_SIGNALS:
    void captureFinished(int runId);
    void captureFailed(const QString& error);
    void historyChanged();

private:
    Database& m_db;
    QProcess* m_proc = nullptr;
    QString m_captureFile, m_captureLabel, m_captureProfile, m_captureExe;
    int m_captureSeconds = 0;
    bool m_triedLegacyArgs = false;
    void launch(bool legacyArgs);
};

} // namespace d2cm
