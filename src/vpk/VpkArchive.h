#pragma once
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic>
#include <functional>
#include <memory>

class QFile;

namespace d2cm {

/// One file stored in a VPK directory tree.
struct VpkEntry {
    QString path;              ///< normalised "dir/name.ext"
    quint32 crc = 0;
    quint16 preloadSize = 0;
    quint16 archiveIndex = 0;  ///< 0x7FFF = stored inside the _dir file
    quint32 offset = 0;
    quint32 length = 0;
    qint64 preloadOffset = 0;  ///< absolute offset of preload bytes in the _dir file

    qint64 totalSize() const { return qint64(preloadSize) + length; }
    bool inDirFile() const { return archiveIndex == 0x7FFF; }
};

/// Result of an integrity check.
struct VpkVerifyReport {
    int checked = 0;
    int crcFailures = 0;
    int readFailures = 0;
    QStringList failedPaths;          ///< capped at 200 entries
    bool treeMd5Present = false;
    bool treeMd5Ok = false;
    bool wholeFileMd5Ok = false;
    int archiveChunksChecked = 0;
    int archiveChunkFailures = 0;
    bool cancelled = false;
    bool ok() const {
        return !cancelled && crcFailures == 0 && readFailures == 0 &&
               (!treeMd5Present || treeMd5Ok) && archiveChunkFailures == 0;
    }
};

/// Read-only parser for Valve VPK archives (versions 1 and 2, single-file
/// and multi-chunk "_dir.vpk" + "_000.vpk" sets).
///
/// The reader never writes to the archive. It is used to inspect the game's
/// own pak01_dir.vpk (read-only) and mods in the local library.
class VpkArchive {
public:
    VpkArchive();
    ~VpkArchive();
    VpkArchive(const VpkArchive&) = delete;
    VpkArchive& operator=(const VpkArchive&) = delete;

    bool open(const QString& path, QString* error = nullptr);
    void close();
    bool isOpen() const { return m_open; }

    QString path() const { return m_path; }
    quint32 version() const { return m_version; }
    quint32 treeSize() const { return m_treeSize; }
    quint32 headerSize() const { return m_version == 2 ? 28u : 12u; }
    bool hasSignature() const { return m_signatureSize > 0; }
    bool isMultiChunk() const { return m_isDirFile; }
    int archiveCount() const { return m_archiveCount; }
    QStringList missingArchives() const;
    qint64 totalDataSize() const { return m_totalData; }

    const QVector<VpkEntry>& entries() const { return m_entries; }
    const VpkEntry* find(const QString& path) const;
    QStringList extensions() const;  ///< distinct extensions, sorted

    /// Reads the complete file content (preload + archive data).
    QByteArray read(const VpkEntry& e, QString* error = nullptr) const;

    /// Extracts @p e to destDir/<entry path>. Refuses paths escaping destDir.
    bool extract(const VpkEntry& e, const QString& destDir, QString* error = nullptr) const;

    using Progress = std::function<void(int done, int total)>;
    /// Verifies every entry's CRC32 plus the MD5 sections when present (v2).
    VpkVerifyReport verify(const Progress& progress = {}, const std::atomic_bool* cancel = nullptr) const;

    /// Archive file name for chunk @p index ("pak01_003.vpk").
    QString archivePath(int index) const;

private:
    bool parseTree(const QByteArray& tree, QString* error);
    QFile* chunk(int index) const;

    QString m_path;
    QString m_baseName;         ///< path without "_dir.vpk"
    bool m_open = false;
    bool m_isDirFile = false;
    quint32 m_version = 0;
    quint32 m_treeSize = 0;
    quint32 m_fileDataSize = 0;
    quint32 m_archiveMd5Size = 0;
    quint32 m_otherMd5Size = 0;
    quint32 m_signatureSize = 0;
    int m_archiveCount = 0;
    qint64 m_totalData = 0;
    QVector<VpkEntry> m_entries;
    QHash<QString, int> m_index;
    mutable QHash<int, std::shared_ptr<QFile>> m_chunks;
};

} // namespace d2cm
