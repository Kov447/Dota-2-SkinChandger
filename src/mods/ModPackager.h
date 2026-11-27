#pragma once
#include "ModLibrary.h"

namespace d2cm {

struct PackOverride {
    QString path;
    QString winner;      ///< mod id whose file was used
    QStringList losers;  ///< mod ids whose copy was dropped
};

struct PackResult {
    bool ok = false;
    QString outputPath;
    int fileCount = 0;
    qint64 bytes = 0;
    QVector<PackOverride> overrides;
    QString error;
};

/// Combines the files of several library mods into one VPK archive in a
/// folder chosen by the user (by default AppPaths::exports()). Mods earlier
/// in @p ordered win when two mods ship the same resource path.
///
/// The packager deliberately has no option to write into the Dota 2 folder:
/// see docs/SAFETY.md for why game-folder deployment is not implemented.
class ModPackager {
public:
    explicit ModPackager(const ModLibrary& lib) : m_lib(lib) {}
    PackResult pack(const QVector<ModRecord>& ordered, const QString& outputPath) const;

private:
    const ModLibrary& m_lib;
};

} // namespace d2cm
