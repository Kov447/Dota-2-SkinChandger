#pragma once
#include <QJsonObject>
#include <QObject>
#include <QUrl>
#include <QVector>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace d2cm {
class Database;
class ModLibrary;

/// A downloadable release described by an update manifest.
struct ReleaseInfo {
    QString version;
    QUrl url;
    QString sha256;          ///< required: lowercase hex
    qint64 size = 0;         ///< optional, 0 = unknown
    QString changelog;
    QString published;

    static ReleaseInfo fromJson(const QJsonObject& o);
    bool isValid(QString* why = nullptr) const;
};

struct ModUpdate {
    QString modId;
    QString currentVersion;
    ReleaseInfo release;
};

struct DownloadedRelease {
    QString version;
    QString file;
    QString sha256;
    QString status;
    QString created;
};

/// Update checks for the app itself, for library mods and for game changes.
///
/// Security model:
///  - HTTPS only; certificate validation is left on; redirects may not
///    downgrade to HTTP.
///  - Every download is checked against the SHA-256 published in the
///    manifest (and the size when given). Files that fail are deleted.
///  - Nothing is installed automatically. The user starts the verified
///    installer; mod updates are imported as a *new version* next to the
///    old one, so rolling back is choosing the previous version.
class UpdateManager : public QObject {
    Q_OBJECT
public:
    UpdateManager(Database& db, QString downloadDir, QObject* parent = nullptr);

    void setManifestUrl(const QUrl& url) { m_manifestUrl = url; }
    QUrl manifestUrl() const { return m_manifestUrl; }

    /// Fetches the app manifest: { "latest": ReleaseInfo, "history": [ReleaseInfo...] }.
    void checkForAppUpdate(const QString& currentVersion);
    /// Downloads and verifies a release into downloadDir/<version>/.
    void downloadRelease(const ReleaseInfo& release);
    /// Checks every library mod that declares an updateUrl.
    void checkModUpdates(ModLibrary& library);
    /// Downloads a mod update (.vpk), verifies it and imports it as a new version.
    void installModUpdate(ModLibrary& library, const ModUpdate& update);

    /// Records the current game version; emits gameVersionChanged when it differs
    /// from the previously seen one. Returns true when it changed.
    bool noteGameVersion(const QString& version, QString* previous = nullptr);

    /// Verified installers kept on disk (for rollback to an earlier build).
    QVector<DownloadedRelease> downloads() const;

    static bool isNewer(const QString& candidate, const QString& current);
    static bool verifyFile(const QString& path, const QString& sha256, qint64 size, QString* error);

Q_SIGNALS:
    void appUpdateAvailable(const d2cm::ReleaseInfo& latest, const QVector<d2cm::ReleaseInfo>& history);
    void appUpToDate(const QVector<d2cm::ReleaseInfo>& history);
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString& file, const QString& version);
    void modUpdatesFound(const QVector<d2cm::ModUpdate>& updates);
    void modUpdateInstalled(const QString& modId, const QString& version);
    void gameVersionChanged(const QString& previous, const QString& current);
    void failed(const QString& error);

private:
    QNetworkReply* get(const QUrl& url);
    bool checkUrl(const QUrl& url, QString* error) const;
    void fetchFile(const QUrl& url, const QString& target, const QString& sha256, qint64 size,
                   std::function<void(bool ok, const QString& error)> done);

    Database& m_db;
    QString m_downloadDir;
    QUrl m_manifestUrl;
    QNetworkAccessManager* m_nam;
};

} // namespace d2cm

Q_DECLARE_METATYPE(d2cm::ReleaseInfo)
