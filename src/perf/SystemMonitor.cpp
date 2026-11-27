#include "SystemMonitor.h"
#include "core/FileUtil.h"

#include <QDir>
#include <QTimer>
#include <algorithm>
#include <vector>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <pdh.h>
#  include <pdhmsg.h>
#  include <psapi.h>
#  include <tlhelp32.h>
#endif

namespace d2cm {

struct SystemMonitor::Impl {
    QTimer timer;
    quint64 prevIdle = 0, prevTotal = 0;
    bool havePrev = false;
#ifdef Q_OS_WIN
    PDH_HQUERY gpuQuery = nullptr;
    PDH_HCOUNTER gpuCounter = nullptr;
    bool gpuReady = false;
#endif
};

SystemMonitor::SystemMonitor(QObject* parent) : QObject(parent), d(std::make_unique<Impl>())
{
    qRegisterMetaType<d2cm::SystemSample>();
    connect(&d->timer, &QTimer::timeout, this, [this] { Q_EMIT sampled(sample()); });
#ifdef Q_OS_WIN
    if (PdhOpenQueryW(nullptr, 0, &d->gpuQuery) == ERROR_SUCCESS) {
        // Wildcard counter over all 3D engines of all processes.
        if (PdhAddEnglishCounterW(d->gpuQuery, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0,
                                  &d->gpuCounter) == ERROR_SUCCESS) {
            PdhCollectQueryData(d->gpuQuery);
            d->gpuReady = true;
        }
    }
#endif
}

SystemMonitor::~SystemMonitor()
{
#ifdef Q_OS_WIN
    if (d->gpuQuery) PdhCloseQuery(d->gpuQuery);
#endif
}

void SystemMonitor::start(int intervalMs)
{
    sample();  // prime CPU deltas
    d->timer.start(intervalMs);
}
void SystemMonitor::stop() { d->timer.stop(); }
bool SystemMonitor::isRunning() const { return d->timer.isActive(); }

SystemSample SystemMonitor::sample()
{
    SystemSample s;
    quint64 idle = 0, total = 0;
    bool cpuOk = false;
#ifdef Q_OS_WIN
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu)) {
        auto v = [](const FILETIME& f) { return (quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
        idle = v(fi);
        total = v(fk) + v(fu);  // kernel time includes idle time
        cpuOk = true;
    }
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        s.memTotalMB = qint64(ms.ullTotalPhys / (1024 * 1024));
        s.memUsedMB = qint64((ms.ullTotalPhys - ms.ullAvailPhys) / (1024 * 1024));
    }
    if (d->gpuReady && PdhCollectQueryData(d->gpuQuery) == ERROR_SUCCESS) {
        DWORD bufSize = 0, count = 0;
        PdhGetFormattedCounterArrayW(d->gpuCounter, PDH_FMT_DOUBLE, &bufSize, &count, nullptr);
        if (bufSize > 0) {
            std::vector<unsigned char> buf(bufSize);
            auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
            if (PdhGetFormattedCounterArrayW(d->gpuCounter, PDH_FMT_DOUBLE, &bufSize, &count, items) == ERROR_SUCCESS) {
                double sum = 0;
                for (DWORD i = 0; i < count; ++i)
                    if (items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA) sum += items[i].FmtValue.doubleValue;
                s.gpuPercent = std::min(100.0, sum);
            }
        }
    }
#else
    const QByteArray stat = FileUtil::readFile(QStringLiteral("/proc/stat"));
    const QList<QByteArray> f = stat.left(stat.indexOf('\n')).simplified().split(' ');
    if (f.size() >= 5 && f[0] == "cpu") {
        for (int i = 1; i < f.size(); ++i) total += f[i].toULongLong();
        idle = f[4].toULongLong() + (f.size() > 5 ? f[5].toULongLong() : 0);
        cpuOk = true;
    }
    const QString mem = QString::fromUtf8(FileUtil::readFile(QStringLiteral("/proc/meminfo")));
    qint64 totalKb = 0, availKb = 0;
    for (const QString& line : mem.split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("MemTotal:"))) totalKb = line.simplified().section(QLatin1Char(' '), 1, 1).toLongLong();
        else if (line.startsWith(QLatin1String("MemAvailable:"))) availKb = line.simplified().section(QLatin1Char(' '), 1, 1).toLongLong();
    }
    s.memTotalMB = totalKb / 1024;
    s.memUsedMB = (totalKb - availKb) / 1024;
#endif
    if (cpuOk) {
        if (d->havePrev && total > d->prevTotal) {
            const double dt = double(total - d->prevTotal);
            const double di = double(idle - d->prevIdle);
            s.cpuPercent = std::clamp(100.0 * (1.0 - di / dt), 0.0, 100.0);
        }
        d->prevIdle = idle;
        d->prevTotal = total;
        d->havePrev = true;
    }
    return s;
}

QVector<ProcessInfo> SystemMonitor::processes()
{
    QVector<ProcessInfo> out;
#ifdef Q_OS_WIN
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return out;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            ProcessInfo p;
            p.pid = pe.th32ProcessID;
            p.name = QString::fromWCharArray(pe.szExeFile);
            // Query-only access; never opened for writing or reading memory.
            if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID)) {
                PROCESS_MEMORY_COUNTERS pmc{};
                if (K32GetProcessMemoryInfo(h, &pmc, sizeof(pmc))) p.memoryMB = qint64(pmc.WorkingSetSize / (1024 * 1024));
                CloseHandle(h);
            }
            out << p;
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
#else
    const QDir proc(QStringLiteral("/proc"));
    for (const QString& e : proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool isNum = false;
        const qint64 pid = e.toLongLong(&isNum);
        if (!isNum) continue;
        ProcessInfo p;
        p.pid = pid;
        p.name = QString::fromUtf8(FileUtil::readFile(QStringLiteral("/proc/%1/comm").arg(e)).trimmed());
        const QList<QByteArray> statm = FileUtil::readFile(QStringLiteral("/proc/%1/statm").arg(e)).split(' ');
        if (statm.size() > 1) p.memoryMB = statm[1].toLongLong() * 4096 / (1024 * 1024);
        if (!p.name.isEmpty()) out << p;
    }
#endif
    std::sort(out.begin(), out.end(), [](const ProcessInfo& a, const ProcessInfo& b) { return a.memoryMB > b.memoryMB; });
    return out;
}

} // namespace d2cm
