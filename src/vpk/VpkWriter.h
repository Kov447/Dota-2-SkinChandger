#pragma once
#include <QByteArray>
#include <QMap>
#include <QString>

namespace d2cm {

/// Builds a single-file VPK v2 archive (all data stored in the file
/// itself, archive index 0x7FFF) including the tree/whole-file MD5 section.
/// Used to package mods from the local library into one archive that the
/// user can inspect or share. It never writes into the game directory.
class VpkWriter {
public:
    /// Adds or replaces a file. @p internalPath is normalised (lowercase, '/').
    void addFile(const QString& internalPath, const QByteArray& data);
    bool addFileFromDisk(const QString& internalPath, const QString& diskPath, QString* error = nullptr);
    int fileCount() const { return int(m_files.size()); }
    bool contains(const QString& internalPath) const;

    bool write(const QString& outPath, QString* error = nullptr) const;

private:
    QMap<QString, QByteArray> m_files;  // sorted -> deterministic output
};

} // namespace d2cm
