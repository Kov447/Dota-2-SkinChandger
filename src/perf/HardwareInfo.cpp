#include "HardwareInfo.h"
#include "core/FileUtil.h"
#include "core/I18n.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QSettings>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <dxgi.h>
#  include <winioctl.h>
#endif

namespace d2cm {

namespace {

#ifdef Q_OS_WIN
QString winStorageType(const QString& root)
{
    // root like "C:/" -> \\.\C:
    const QString dev = QStringLiteral("\\\\.\\") + root.left(2);
    HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(dev.utf16()), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return QStringLiteral("Unknown");
    STORAGE_PROPERTY_QUERY q{};
    q.PropertyId = StorageDeviceSeekPenaltyProperty;
    q.QueryType = PropertyStandardQuery;
    DEVICE_SEEK_PENALTY_DESCRIPTOR d{};
    DWORD bytes = 0;
    QString r = QStringLiteral("Unknown");
    if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), &d, sizeof(d), &bytes, nullptr) &&
        bytes >= sizeof(d))
        r = d.IncursSeekPenalty ? QStringLiteral("HDD") : QStringLiteral("SSD");
    CloseHandle(h);
    return r;
}
#else
QString linuxStorageType(const QString& path)
{
    const QStorageInfo si(path);
    QString dev = QString::fromLocal8Bit(si.device());   // /dev/nvme0n1p2, /dev/sda1
    dev = dev.section(QLatin1Char('/'), -1);
    if (dev.isEmpty()) return QStringLiteral("Unknown");
    // Strip partition suffix to find the block device.
    QStringList candidates{dev};
    QString base = dev;
    while (!base.isEmpty() && base.back().isDigit()) base.chop(1);
    if (base.endsWith(QLatin1Char('p'))) candidates << base.left(base.size() - 1);
    candidates << base;
    for (const QString& c : candidates) {
        bool ok = false;
        const QByteArray v = FileUtil::readFile(QStringLiteral("/sys/block/%1/queue/rotational").arg(c), &ok).trimmed();
        if (ok) return v == "1" ? QStringLiteral("HDD") : QStringLiteral("SSD");
    }
    return QStringLiteral("Unknown");
}
#endif

} // namespace

QString HardwareInfo::storageTypeFor(const QString& path)
{
#ifdef Q_OS_WIN
    return winStorageType(QStorageInfo(path).rootPath());
#else
    return linuxStorageType(path);
#endif
}

void HardwareInfo::detectScreen()
{
    if (!qGuiApp) return;
    if (const QScreen* s = QGuiApplication::primaryScreen()) {
        const QSize px = s->size() * s->devicePixelRatio();
        screenWidth = px.width();
        screenHeight = px.height();
        refreshRate = s->refreshRate();
    }
}

HardwareInfo HardwareInfo::detect(bool includeScreen)
{
    HardwareInfo h;
    h.cpuCores = QThread::idealThreadCount();
    h.osName = QSysInfo::prettyProductName();
    h.osBuild = QSysInfo::kernelVersion();

#ifdef Q_OS_WIN
    {
        QSettings reg(QStringLiteral("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"),
                      QSettings::NativeFormat);
        h.cpuName = reg.value(QStringLiteral("ProcessorNameString")).toString().trimmed();
    }
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) h.ramMB = qint64(ms.ullTotalPhys / (1024 * 1024));

    IDXGIFactory1* factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory) {
        IDXGIAdapter1* adapter = nullptr;
        SIZE_T bestVram = 0;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
                desc.DedicatedVideoMemory >= bestVram) {
                bestVram = desc.DedicatedVideoMemory;
                h.gpuName = QString::fromWCharArray(desc.Description);
                h.gpuVramMB = qint64(desc.DedicatedVideoMemory / (1024 * 1024));
            }
            adapter->Release();
        }
        factory->Release();
    }
#else
    {
        const QString info = QString::fromUtf8(FileUtil::readFile(QStringLiteral("/proc/cpuinfo")));
        for (const QString& line : info.split(QLatin1Char('\n')))
            if (line.startsWith(QLatin1String("model name"))) {
                h.cpuName = line.section(QLatin1Char(':'), 1).trimmed();
                break;
            }
        const QString mem = QString::fromUtf8(FileUtil::readFile(QStringLiteral("/proc/meminfo")));
        for (const QString& line : mem.split(QLatin1Char('\n')))
            if (line.startsWith(QLatin1String("MemTotal:"))) {
                h.ramMB = line.simplified().section(QLatin1Char(' '), 1, 1).toLongLong() / 1024;
                break;
            }
        // GPU: PCI vendor of the first DRM card.
        const QByteArray vendor = FileUtil::readFile(QStringLiteral("/sys/class/drm/card0/device/vendor")).trimmed();
        if (vendor == "0x10de") h.gpuName = QStringLiteral("NVIDIA GPU");
        else if (vendor == "0x1002") h.gpuName = QStringLiteral("AMD GPU");
        else if (vendor == "0x8086") h.gpuName = QStringLiteral("Intel GPU");
    }
#endif
    if (h.cpuName.isEmpty()) h.cpuName = QSysInfo::currentCpuArchitecture();

    if (includeScreen) h.detectScreen();

    for (const QStorageInfo& s : QStorageInfo::mountedVolumes()) {
        if (!s.isValid() || !s.isReady() || s.isReadOnly() || s.bytesTotal() < 8LL * 1024 * 1024 * 1024) continue;
#ifndef Q_OS_WIN
        const QString fs = QString::fromLatin1(s.fileSystemType());
        if (fs == QLatin1String("tmpfs") || fs == QLatin1String("overlay") || fs == QLatin1String("squashfs")) continue;
#endif
        DriveInfo d;
        d.root = s.rootPath();
        d.totalBytes = s.bytesTotal();
        d.freeBytes = s.bytesAvailable();
        d.type = storageTypeFor(d.root);
        h.drives << d;
        if (h.drives.size() >= 8) break;
    }
    return h;
}

HardwareTier HardwareInfo::tier() const
{
    int score = 0;
    if (ramMB >= 15000) score += 2; else if (ramMB >= 7500) score += 1;
    if (cpuCores >= 12) score += 2; else if (cpuCores >= 6) score += 1;
    if (gpuVramMB >= 6000) score += 2; else if (gpuVramMB >= 3000) score += 1;
    if (score >= 5) return HardwareTier::High;
    if (score >= 2) return HardwareTier::Mid;
    return HardwareTier::LowEnd;
}

QString HardwareInfo::tierLabel() const
{
    switch (tier()) {
    case HardwareTier::LowEnd: return T("Entry level");
    case HardwareTier::Mid: return T("Mid range");
    case HardwareTier::High: return T("High end");
    }
    return {};
}

} // namespace d2cm
