#pragma once
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace d2cm {
class BackupManager;
struct DotaInstall;

/// Where a setting is written.
enum class SettingTarget {
    Autoexec,     ///< game/dota/cfg/autoexec.cfg (managed block)
    Video,        ///< game/dota/cfg/video.txt (existing keys only)
    LaunchOption, ///< Steam launch options (copied by the user)
};

struct OptimizerSetting {
    SettingTarget target;
    QString key;
    QString value;          ///< empty for flag-only launch options
    const char* why;        ///< English explanation (translated via T())
};

struct OptimizerProfile {
    QString id;             ///< max_fps, balanced, max_quality, low_end, competitive
    const char* name;
    const char* summary;
    QVector<OptimizerSetting> settings;
};

/// One row in the before/after comparison.
struct SettingChange {
    OptimizerSetting setting;
    QString current;        ///< current value ("" = not set)
    bool applicable = true; ///< false when the key is missing from video.txt
    QString note;
};

struct ApplyResult {
    bool ok = false;
    int written = 0;
    int skipped = 0;
    std::optional<int> backupId;
    QString launchOptions;  ///< for the user to paste into Steam
    QString error;
};

/// Configuration-file based performance optimiser.
///
/// It only edits the player's own config files with documented console
/// variables, always takes a backup first, and refuses to run while the
/// game is open. It never touches the registry, Windows services, power
/// plans, drivers or security features. FPS gains depend on the hardware
/// bottleneck and are not promised; use the Benchmark page to measure.
class Optimizer {
public:
    static const QVector<OptimizerProfile>& profiles();
    static const OptimizerProfile* profile(const QString& id);
    /// Suggested profile for a hardware tier (0 low, 1 mid, 2 high).
    static QString recommendedProfile(int tier);

    explicit Optimizer(const DotaInstall& install);

    QString autoexecPath() const;
    QString videoPath() const;

    /// Reads current values for every setting of @p p.
    QVector<SettingChange> preview(const OptimizerProfile& p) const;

    /// Current video.txt settings (key -> value).
    QVector<QPair<QString, QString>> currentVideoSettings() const;

    /// Applies the profile: backup -> write managed autoexec block -> update
    /// existing video.txt keys. @p resolution optionally sets defaultres.
    ApplyResult apply(const OptimizerProfile& p, BackupManager& backups, bool gameRunning,
                      const QSize* resolution = nullptr) const;

    /// Removes the app-managed block from autoexec.cfg (user lines are kept).
    bool removeManagedBlock(BackupManager& backups, QString* error = nullptr) const;
    /// Restores the most recent optimizer backup.
    bool restoreLastBackup(BackupManager& backups, QString* error = nullptr) const;

    static QString launchOptionsFor(const OptimizerProfile& p);

    // Exposed for unit tests.
    static QString replaceManagedBlock(const QString& autoexec, const QString& profileId,
                                       const QVector<OptimizerSetting>& cvars);
    static QString stripManagedBlock(const QString& autoexec);
    static QString cvarValue(const QString& autoexec, const QString& cvar);
    static QString setVideoKeys(const QString& videoTxt, const QVector<QPair<QString, QString>>& kv, int* updated,
                                QStringList* missing);

private:
    QString m_cfgDir;
    bool m_valid = false;
};

} // namespace d2cm
