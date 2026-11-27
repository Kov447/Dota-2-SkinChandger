#include "UpdateManager.h"
#include "core/Database.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "core/SemVer.h"
#include "mods/ModLibrary.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSqlQuery>
#include <memory>

namespace d2cm {

namespace {
constexpr qint64 kMaxManifestBytes = 1024 * 1024;
constexpr qint64 kMaxDownloadBytes = 1024LL * 1024 * 1024;
}

ReleaseInfo ReleaseInfo::fromJson(const QJsonObject& o)
{
    ReleaseInfo r;
    r.version = o.value(QLatin1String("version")).toString();
    r.url = QUrl(o.value(QLatin1String("url")).toString());
    r.sha256 = o.value(QLatin1String("sha256")).toString().toLower();
    r.size = qint64(o.value(QLatin1String("size")).toDouble());
    r.changelog = o.value(QLatin1String("changelog")).toString();
    r.published = o.value(QLatin1String("published")).toString();
    return r;
}

bool ReleaseInfo::isValid(QString* why) const
{
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    if (!SemVer::parse(version).valid) { if (why) *why = QStringLiteral("invalid version"); return false; }
    if (url.scheme() != QLatin1String("https")) { if (why) *why = QStringLiteral("download URL is not HTTPS"); return false; }
    if (!hex.match(sha256).hasMatch()) { if (why) *why = QStringLiteral("missing or malformed sha256"); return false; }
    return true;
}

UpdateManager::UpdateManager(Database& db, QString downloadDir, QObject* parent)
    : QObject(parent), m_db(db), m_downloadDir(std::move(downloadDir)), m_nam(new QNetworkAccessManager(this))
{
    qRegisterMetaType<d2cm::ReleaseInfo>();
    m_nam->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    QDir().mkpath(m_downloadDir);
}

bool UpdateManager::isNewer(const QString& candidate, const QString& current)
{
    return SemVer::parse(current) < SemVer::parse(candidate);
}

bool UpdateManager::checkUrl(const QUrl& url, QString* error) const
{
    if (!url.isValid() || url.scheme() != QLatin1String("https")) {
        if (error) *error = T("Only HTTPS update sources are allowed.");
        return false;
    }
    return true;
}

QNetworkReply* UpdateManager::get(const QUrl& url)
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("D2CosmeticManager/%1").arg(QStringLiteral(D2CM_VERSION)));
    req.setTransferTimeout(30000);
    return m_nam->get(req);
}

bool UpdateManager::verifyFile(const QString& path, const QString& sha256, qint64 size, QString* error)
{
    const QFileInfo fi(path);
    if (!fi.exists()) {
        if (error) *error = T("Downloaded file is missing.");
        return false;
    }
    if (size > 0 && fi.size() != size) {
        if (error) *error = T("Size mismatch: expected %1 bytes, got %2.").arg(size).arg(fi.size());
        return false;
    }
    const QString actual = FileUtil::sha256File(path);
    if (actual.compare(sha256, Qt::CaseInsensitive) != 0) {
        if (error) *error = T("SHA-256 mismatch: the file is corrupt or has been tampered with.");
        return false;
    }
    return true;
}

void UpdateManager::checkForAppUpdate(const QString& currentVersion)
{
    QString err;
    if (m_manifestUrl.isEmpty()) {
        Q_EMIT failed(T("No update source is configured. Set an HTTPS manifest URL in Settings."));
        return;
    }
    if (!checkUrl(m_manifestUrl, &err)) {
        Q_EMIT failed(err);
        return;
    }
    QNetworkReply* r = get(m_manifestUrl);
    connect(r, &QNetworkReply::downloadProgress, r, [r](qint64 rec, qint64) {
        if (rec > kMaxManifestBytes) r->abort();
    });
    connect(r, &QNetworkReply::finished, this, [this, r, currentVersion] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) {
            Q_EMIT failed(T("Update check failed: %1").arg(r->errorString()));
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(r->readAll()).object();
        const ReleaseInfo latest = ReleaseInfo::fromJson(root.value(QLatin1String("latest")).toObject());
        QVector<ReleaseInfo> history;
        for (const QJsonValue& v : root.value(QLatin1String("history")).toArray()) {
            const ReleaseInfo h = ReleaseInfo::fromJson(v.toObject());
            if (h.isValid()) history << h;
        }
        QString why;
        if (!latest.isValid(&why)) {
            Q_EMIT failed(T("The update manifest is invalid: %1").arg(why));
            return;
        }
        if (isNewer(latest.version, currentVersion)) Q_EMIT appUpdateAvailable(latest, history);
        else Q_EMIT appUpToDate(history);
    });
}

void UpdateManager::fetchFile(const QUrl& url, const QString& target, const QString& sha256, qint64 size,
                              std::function<void(bool, const QString&)> done)
{
    QString err;
    if (!checkUrl(url, &err)) {
        done(false, err);
        return;
    }
    QDir().mkpath(QFileInfo(target).absolutePath());
    auto file = std::make_shared<QSaveFile>(target);
    if (!file->open(QIODevice::WriteOnly)) {
        done(false, file->errorString());
        return;
    }
    QNetworkReply* r = get(url);
    connect(r, &QNetworkReply::readyRead, r, [r, file] { file->write(r->readAll()); });
    connect(r, &QNetworkReply::downloadProgress, this, [this, r](qint64 rec, qint64 total) {
        if (rec > kMaxDownloadBytes) r->abort();
        Q_EMIT downloadProgress(rec, total);
    });
    connect(r, &QNetworkReply::finished, this, [r, file, target, sha256, size, done] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) {
            file->cancelWriting();
            done(false, T("Download failed: %1").arg(r->errorString()));
            return;
        }
        file->write(r->readAll());
        if (!file->commit()) {
            done(false, file->errorString());
            return;
        }
        QString e;
        if (!verifyFile(target, sha256, size, &e)) {
            QFile::remove(target);
            done(false, e);
            return;
        }
        done(true, {});
    });
}

void UpdateManager::downloadRelease(const ReleaseInfo& release)
{
    QString why;
    if (!release.isValid(&why)) {
        Q_EMIT failed(T("The update manifest is invalid: %1").arg(why));
        return;
    }
    const QString name = FileUtil::sanitizeFileName(QFileInfo(release.url.path()).fileName());
    const QString target = m_downloadDir + QLatin1Char('/') + FileUtil::sanitizeFileName(release.version) + QLatin1Char('/') + name;
    fetchFile(release.url, target, release.sha256, release.size, [this, release, target](bool ok, const QString& err) {
        m_db.exec(QStringLiteral("INSERT INTO update_history(created_at, version, file, sha256, status) VALUES(?,?,?,?,?)"),
                  {QDateTime::currentDateTime().toString(Qt::ISODate), release.version, target, release.sha256,
                   ok ? QStringLiteral("verified") : QStringLiteral("failed")});
        if (ok) Q_EMIT downloadFinished(target, release.version);
        else Q_EMIT failed(err);
    });
}

QVector<DownloadedRelease> UpdateManager::downloads() const
{
    QVector<DownloadedRelease> out;
    QSqlQuery q(m_db.db());
    q.exec(QStringLiteral("SELECT version, file, sha256, status, created_at FROM update_history "
                          "WHERE status='verified' ORDER BY id DESC"));
    while (q.next()) {
        DownloadedRelease d{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString(),
                            q.value(4).toString()};
        // Re-verify on listing: only offer files that still match their checksum.
        if (QFile::exists(d.file) && FileUtil::sha256File(d.file) == d.sha256) out << d;
    }
    return out;
}

void UpdateManager::checkModUpdates(ModLibrary& library)
{
    struct State { int pending = 0; QVector<ModUpdate> found; QStringList errors; };
    auto st = std::make_shared<State>();
    QVector<ModRecord> withUrl;
    for (const ModRecord& m : library.list())
        if (!m.manifest.updateUrl.isEmpty()) withUrl << m;
    if (withUrl.isEmpty()) {
        Q_EMIT modUpdatesFound({});
        return;
    }
    st->pending = int(withUrl.size());
    for (const ModRecord& m : withUrl) {
        const QUrl url(m.manifest.updateUrl);
        QString err;
        if (!checkUrl(url, &err)) {
            if (--st->pending == 0) Q_EMIT modUpdatesFound(st->found);
            continue;
        }
        QNetworkReply* r = get(url);
        const QString id = m.id(), cur = m.manifest.version;
        connect(r, &QNetworkReply::finished, this, [this, r, st, id, cur] {
            r->deleteLater();
            if (r->error() == QNetworkReply::NoError) {
                const ReleaseInfo rel = ReleaseInfo::fromJson(QJsonDocument::fromJson(r->readAll()).object());
                if (rel.isValid() && isNewer(rel.version, cur)) st->found << ModUpdate{id, cur, rel};
            }
            if (--st->pending == 0) Q_EMIT modUpdatesFound(st->found);
        });
    }
}

void UpdateManager::installModUpdate(ModLibrary& library, const ModUpdate& update)
{
    const auto rec = library.get(update.modId);
    if (!rec) {
        Q_EMIT failed(T("Mod not found"));
        return;
    }
    QString why;
    if (!update.release.isValid(&why)) {
        Q_EMIT failed(T("The update descriptor is invalid: %1").arg(why));
        return;
    }
    const QString target = m_downloadDir + QStringLiteral("/mods/") + update.modId + QLatin1Char('-') +
                           FileUtil::sanitizeFileName(update.release.version) + QStringLiteral(".vpk");
    ModManifest meta = rec->manifest;
    meta.version = update.release.version;
    meta.changelog = update.release.changelog;
    fetchFile(update.release.url, target, update.release.sha256, update.release.size,
              [this, &library, meta, target](bool ok, const QString& err) {
                  if (!ok) {
                      Q_EMIT failed(err);
                      return;
                  }
                  QString e;
                  if (!library.importVpk(target, meta, &e)) {
                      Q_EMIT failed(e);
                      return;
                  }
                  QFile::remove(target);
                  Q_EMIT modUpdateInstalled(meta.id, meta.version);
              });
}

bool UpdateManager::noteGameVersion(const QString& version, QString* previous)
{
    if (version.isEmpty()) return false;
    QSqlQuery q(m_db.db());
    q.exec(QStringLiteral("SELECT value FROM settings WHERE key='game/lastSeenVersion'"));
    const QString prev = q.next() ? q.value(0).toString() : QString();
    if (previous) *previous = prev;
    if (prev == version) return false;
    m_db.exec(QStringLiteral("INSERT INTO settings(key, value) VALUES('game/lastSeenVersion', ?) "
                             "ON CONFLICT(key) DO UPDATE SET value=excluded.value"), {version});
    m_db.exec(QStringLiteral("INSERT OR IGNORE INTO game_versions(version, first_seen) VALUES(?, ?)"),
              {version, QDateTime::currentDateTime().toString(Qt::ISODate)});
    if (prev.isEmpty()) return false;   // first run: nothing to compare with
    Q_EMIT gameVersionChanged(prev, version);
    return true;
}

} // namespace d2cm
