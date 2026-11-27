#pragma once
#include <QString>

namespace d2cm {

/// Central place for every directory the application writes to.
/// Nothing here ever points inside the Dota 2 installation: the app keeps
/// all of its own data (library, backups, logs, update cache) in the
/// per-user application data directory.
class AppPaths {
public:
    /// Override the root (used by tests and the --data-dir CLI switch).
    static void setRootOverride(const QString& root);

    static QString root();          ///< %APPDATA%/D2CosmeticManager
    static QString database();      ///< root/d2cm.sqlite
    static QString library();       ///< root/library  (imported mods)
    static QString backups();       ///< root/backups
    static QString logs();          ///< root/logs
    static QString updates();       ///< root/updates  (downloaded installers)
    static QString exports();       ///< root/exports  (built VPKs, reports)

    /// Creates every directory above; returns false if any failed.
    static bool ensureAll();
};

} // namespace d2cm
