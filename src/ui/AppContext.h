#pragma once
#include "backup/BackupManager.h"
#include "core/Database.h"
#include "core/SettingsStore.h"
#include "game/DotaLocator.h"
#include "game/HeroCatalog.h"
#include "mods/ModLibrary.h"
#include "perf/Benchmark.h"
#include "perf/HardwareInfo.h"
#include "perf/SystemMonitor.h"
#include "profiles/ProfileManager.h"
#include "update/UpdateManager.h"

#include <QObject>
#include <QSet>
#include <memory>

namespace d2cm {
struct CompatReport;

/// Owns every service and exposes them to the UI. Slow work (game
/// detection, hero list, hardware probing, game file index) runs on worker
/// threads and is announced through signals.
class AppContext : public QObject {
    Q_OBJECT
public:
    explicit AppContext(QObject* parent = nullptr);
    ~AppContext() override;

    bool initialize(QString* error);

    Database& db() { return *m_db; }
    SettingsStore& settings() { return *m_settings; }
    ModLibrary& library() { return *m_library; }
    ProfileManager& profiles() { return *m_profiles; }
    BackupManager& backups() { return *m_backups; }
    Benchmark& benchmark() { return *m_benchmark; }
    UpdateManager& updates() { return *m_updates; }
    SystemMonitor& monitor() { return *m_monitor; }

    const DotaInstall& install() const { return m_install; }
    const HeroCatalog& heroes() const { return m_heroes; }
    const HardwareInfo& hardware() const { return m_hardware; }
    bool hardwareReady() const { return m_hardwareReady; }
    const QSet<QString>& gamePaths() const { return m_gamePaths; }
    bool gamePathsLoaded() const { return m_gamePathsLoaded; }

    /// Re-detects Dota 2 (and reloads heroes) asynchronously.
    void refreshInstall();
    void loadHardware();
    /// Loads the list of files in the game's pak01 (for compatibility checks).
    void loadGamePaths();

    /// Enabled mods of the active profile in priority order.
    QVector<ModRecord> enabledMods() const;
    int activeProfileId() const { return m_profiles->activeId(); }
    bool isEnabled(const QString& modId) const;
    void setEnabled(const QString& modId, bool on);

    /// Runs the compatibility engine on the active profile (synchronous, fast).
    CompatReport analyzeActiveProfile() const;

    /// Human readable list of hero names known from the game or from mods.
    QStringList knownHeroShortNames() const;

Q_SIGNALS:
    void installChanged();
    void heroesChanged();
    void hardwareChanged();
    void gamePathsChanged();
    void modsChanged();
    void profileChanged();

private:
    std::unique_ptr<Database> m_db;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<ModLibrary> m_library;
    std::unique_ptr<ProfileManager> m_profiles;
    std::unique_ptr<BackupManager> m_backups;
    std::unique_ptr<Benchmark> m_benchmark;
    std::unique_ptr<UpdateManager> m_updates;
    std::unique_ptr<SystemMonitor> m_monitor;
    DotaInstall m_install;
    HeroCatalog m_heroes;
    HardwareInfo m_hardware;
    bool m_hardwareReady = false;
    QSet<QString> m_gamePaths;
    bool m_gamePathsLoaded = false;
    bool m_loadingPaths = false;
};

} // namespace d2cm
