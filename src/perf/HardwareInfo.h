#pragma once
#include <QString>
#include <QVector>

namespace d2cm {

struct DriveInfo {
    QString root;        ///< "C:/" or mount point
    QString type;        ///< "SSD", "HDD" or "Unknown"
    qint64 totalBytes = 0;
    qint64 freeBytes = 0;
};

enum class HardwareTier { LowEnd, Mid, High };

/// Static hardware snapshot. Uses documented, read-only OS APIs
/// (registry reads, DXGI adapter enumeration, GlobalMemoryStatusEx,
/// IOCTL_STORAGE_QUERY_PROPERTY). Nothing is changed.
struct HardwareInfo {
    QString cpuName;
    int cpuCores = 0;       ///< logical processors
    QString gpuName;
    qint64 gpuVramMB = 0;
    qint64 ramMB = 0;
    QString osName;
    QString osBuild;
    int screenWidth = 0;
    int screenHeight = 0;
    double refreshRate = 0;
    QVector<DriveInfo> drives;

    /// @p includeScreen must be false when called off the GUI thread.
    static HardwareInfo detect(bool includeScreen = true);
    void detectScreen();
    /// Storage type of the drive containing @p path ("SSD"/"HDD"/"Unknown").
    static QString storageTypeFor(const QString& path);

    HardwareTier tier() const;
    QString tierLabel() const;   ///< translated
};

} // namespace d2cm
