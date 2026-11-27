#pragma once
#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QVector>
#include <optional>

namespace d2cm {
class Database;
class ProfileManager;

struct BackupEntry {
    QString original;   ///< absolute path of the backed-up file
    QString stored;     ///< path inside the backup folder (relative)
    QString sha256;
    bool existed = true;   ///< false: file did not exist; restoring deletes it
};

struct BackupInfo {
    int id = 0;
    QDateTime created;
    QString label;
    QString kind;       ///< "config", "profiles", "pre-restore", ...
    QString dir;
    QVector<BackupEntry> entries;
};

/// Versioned backups stored under AppPaths::backups(). Every backup has a
/// manifest.json with SHA-256 checksums that are verified before restore.
class BackupManager : public QObject {
    Q_OBJECT
public:
    BackupManager(Database& db, QString backupRoot, QObject* parent = nullptr);
    void setProfileManager(ProfileManager* pm) { m_profiles = pm; }

    /// Backs up arbitrary files (missing files are recorded as "did not exist").
    std::optional<int> backupFiles(const QString& label, const QString& kind, const QStringList& files,
                                   QString* error = nullptr);
    /// Exports every profile to JSON inside a new backup.
    std::optional<int> backupProfiles(const QString& label, QString* error = nullptr);

    QVector<BackupInfo> list() const;
    std::optional<BackupInfo> get(int id) const;

    /// Checks that every stored file still matches its checksum.
    bool verify(int id, QStringList* problems = nullptr) const;

    /// Restores a backup. For file backups the current state is first saved
    /// as a "pre-restore" backup so a restore can itself be undone.
    bool restore(int id, QString* error = nullptr, bool safetyBackup = true);
    bool remove(int id, QString* error = nullptr);

    /// Most recent backup of a given kind (e.g. latest optimizer backup).
    std::optional<BackupInfo> latest(const QString& kind) const;

Q_SIGNALS:
    void changed();

private:
    std::optional<int> record(const QString& label, const QString& kind, const QString& dir,
                              const QVector<BackupEntry>& entries, QString* error);
    QString newBackupDir(const QString& kind) const;

    Database& m_db;
    QString m_root;
    ProfileManager* m_profiles = nullptr;
};

} // namespace d2cm
