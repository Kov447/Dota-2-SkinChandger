#pragma once
#include <QString>
#include <QStringList>

namespace d2cm {

/// Everything the app knows about the local Dota 2 installation.
/// All information is gathered by *reading* files; nothing is modified.
struct DotaInstall {
    bool found = false;
    QString steamPath;
    QString installDir;       ///< .../steamapps/common/dota 2 beta
    QString gameDir;          ///< installDir/game/dota
    QString cfgDir;           ///< gameDir/cfg
    QString pakPath;          ///< gameDir/pak01_dir.vpk
    QString clientVersion;    ///< steam.inf ClientVersion
    QString patchVersion;     ///< steam.inf PatchVersion
    QString sourceRevision;   ///< steam.inf SourceRevision
    QString buildId;          ///< appmanifest_570.acf buildid
    QStringList searchPaths;  ///< "Game"/"Mod" search paths from gameinfo.gi
    QString error;

    /// Version string used for compatibility checks (ClientVersion or build id).
    QString versionKey() const { return !clientVersion.isEmpty() ? clientVersion : buildId; }
};

class DotaLocator {
public:
    /// Locates Dota 2. If @p overrideDir is set it is tried first; it may be
    /// the install root, the game/dota folder, or any folder containing steam.inf.
    static DotaInstall locate(const QString& overrideDir = {});

    /// Steam installation path (registry on Windows, well-known dirs elsewhere).
    static QString steamPath();
    /// All Steam library roots listed in libraryfolders.vdf.
    static QStringList steamLibraries(const QString& steamPath);

    /// Reads version and search-path information from an install root.
    static bool inspect(const QString& installDir, DotaInstall* out);

    /// True if a dota2 process is currently running.
    static bool isGameRunning();
};

} // namespace d2cm
