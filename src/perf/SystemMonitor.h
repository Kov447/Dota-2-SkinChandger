#pragma once
#include <QObject>
#include <QVector>
#include <memory>

namespace d2cm {

struct ProcessInfo {
    qint64 pid = 0;
    QString name;
    qint64 memoryMB = 0;   ///< working set / resident set
};

struct SystemSample {
    double cpuPercent = -1;   ///< total CPU utilisation, -1 when unknown
    double gpuPercent = -1;   ///< 3D engine utilisation, -1 when unavailable
    qint64 memUsedMB = 0;
    qint64 memTotalMB = 0;
};

/// Periodic, read-only sampling of CPU / GPU / memory utilisation using
/// documented OS performance APIs (GetSystemTimes, PDH "GPU Engine"
/// counters, /proc on Linux). No process is opened for writing.
class SystemMonitor : public QObject {
    Q_OBJECT
public:
    explicit SystemMonitor(QObject* parent = nullptr);
    ~SystemMonitor() override;

    void start(int intervalMs = 1000);
    void stop();
    bool isRunning() const;

    /// Takes one sample now (CPU% is relative to the previous call).
    SystemSample sample();

    /// Snapshot of running processes, largest memory first.
    static QVector<ProcessInfo> processes();

Q_SIGNALS:
    void sampled(const d2cm::SystemSample& s);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace d2cm

Q_DECLARE_METATYPE(d2cm::SystemSample)
