#include "BackupManager.h"
#include "core/Database.h"
#include "core/FileUtil.h"
#include "profiles/ProfileManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlQuery>

namespace d2cm {

BackupManager::BackupManager(Database& db, QString backupRoot, QObject* parent)
    : QObject(parent), m_db(db), m_root(std::move(backupRoot))
{
    QDir().mkpath(m_root);
}

QString BackupManager::newBackupDir(const QString& kind) const
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    QString dir = m_root + QLatin1Char('/') + stamp + QLatin1Char('-') + FileUtil::sanitizeFileName(kind);
    for (int i = 2; QDir(dir).exists(); ++i) dir += QString::number(i);
    QDir().mkpath(dir + QStringLiteral("/files"));
    return dir;
}

std::optional<int> BackupManager::record(const QString& label, const QString& kind, const QString& dir,
                                         const QVector<BackupEntry>& entries, QString* error)
{
    QJsonArray arr;
    for (const auto& e : entries) {
        QJsonObject o;
        o[QLatin1String("original")] = e.original;
        o[QLatin1String("stored")] = e.stored;
        o[QLatin1String("sha256")] = e.sha256;
        o[QLatin1String("existed")] = e.existed;
        arr.append(o);
    }
    QJsonObject m;
    m[QLatin1String("format")] = QStringLiteral("d2cm-backup/1");
    m[QLatin1String("label")] = label;
    m[QLatin1String("kind")] = kind;
    m[QLatin1String("created")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    m[QLatin1String("entries")] = arr;
    if (!FileUtil::writeFileAtomic(dir + QStringLiteral("/manifest.json"), QJsonDocument(m).toJson(), error))
        return std::nullopt;
    if (!m_db.exec(QStringLiteral("INSERT INTO backups(created_at, label, kind, dir) VALUES(?,?,?,?)"),
                   {QDateTime::currentDateTime().toString(Qt::ISODateWithMs), label, kind, dir}, error))
        return std::nullopt;
    QSqlQuery q(m_db.db());
    q.exec(QStringLiteral("SELECT last_insert_rowid()"));
    q.next();
    Q_EMIT changed();
    return q.value(0).toInt();
}

std::optional<int> BackupManager::backupFiles(const QString& label, const QString& kind, const QStringList& files,
                                              QString* error)
{
    const QString dir = newBackupDir(kind);
    QVector<BackupEntry> entries;
    int n = 0;
    for (const QString& f : files) {
        BackupEntry e;
        e.original = QFileInfo(f).absoluteFilePath();
        if (!QFile::exists(f)) {
            e.existed = false;
            entries << e;
            continue;
        }
        e.stored = QStringLiteral("files/%1_%2").arg(n++).arg(FileUtil::sanitizeFileName(QFileInfo(f).fileName()));
        if (!QFile::copy(f, dir + QLatin1Char('/') + e.stored)) {
            if (error) *error = QStringLiteral("Could not copy %1").arg(f);
            QDir(dir).removeRecursively();
            return std::nullopt;
        }
        e.sha256 = FileUtil::sha256File(dir + QLatin1Char('/') + e.stored);
        entries << e;
    }
    auto id = record(label, kind, dir, entries, error);
    if (!id) QDir(dir).removeRecursively();
    return id;
}

std::optional<int> BackupManager::backupProfiles(const QString& label, QString* error)
{
    if (!m_profiles) {
        if (error) *error = QStringLiteral("Profile manager unavailable");
        return std::nullopt;
    }
    const QString dir = newBackupDir(QStringLiteral("profiles"));
    QVector<BackupEntry> entries;
    int n = 0;
    for (const Profile& p : m_profiles->list()) {
        BackupEntry e;
        e.original = QStringLiteral("profile:") + p.name;
        e.stored = QStringLiteral("files/%1_%2.json").arg(n++).arg(FileUtil::sanitizeFileName(p.name));
        const QByteArray json = m_profiles->exportProfile(p.id);
        if (!FileUtil::writeFileAtomic(dir + QLatin1Char('/') + e.stored, json, error)) {
            QDir(dir).removeRecursively();
            return std::nullopt;
        }
        e.sha256 = FileUtil::sha256(json);
        entries << e;
    }
    auto id = record(label, QStringLiteral("profiles"), dir, entries, error);
    if (!id) QDir(dir).removeRecursively();
    return id;
}

std::optional<BackupInfo> BackupManager::get(int id) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT id, created_at, label, kind, dir FROM backups WHERE id=?"));
    q.addBindValue(id);
    if (!q.exec() || !q.next()) return std::nullopt;
    BackupInfo b;
    b.id = q.value(0).toInt();
    b.created = QDateTime::fromString(q.value(1).toString(), Qt::ISODateWithMs);
    b.label = q.value(2).toString();
    b.kind = q.value(3).toString();
    b.dir = q.value(4).toString();
    const QJsonObject m = QJsonDocument::fromJson(FileUtil::readFile(b.dir + QStringLiteral("/manifest.json"))).object();
    for (const QJsonValue& v : m.value(QLatin1String("entries")).toArray()) {
        const QJsonObject o = v.toObject();
        b.entries << BackupEntry{o.value(QLatin1String("original")).toString(), o.value(QLatin1String("stored")).toString(),
                                 o.value(QLatin1String("sha256")).toString(), o.value(QLatin1String("existed")).toBool(true)};
    }
    return b;
}

QVector<BackupInfo> BackupManager::list() const
{
    QVector<BackupInfo> out;
    QSqlQuery q(m_db.db());
    q.exec(QStringLiteral("SELECT id FROM backups ORDER BY id DESC"));
    QVector<int> ids;
    while (q.next()) ids << q.value(0).toInt();
    for (int id : ids)
        if (auto b = get(id)) out << *b;
    return out;
}

std::optional<BackupInfo> BackupManager::latest(const QString& kind) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT id FROM backups WHERE kind=? ORDER BY id DESC LIMIT 1"));
    q.addBindValue(kind);
    if (q.exec() && q.next()) return get(q.value(0).toInt());
    return std::nullopt;
}

bool BackupManager::verify(int id, QStringList* problems) const
{
    const auto b = get(id);
    if (!b) {
        if (problems) *problems << QStringLiteral("Backup not found");
        return false;
    }
    if (!QFile::exists(b->dir + QStringLiteral("/manifest.json"))) {
        if (problems) *problems << QStringLiteral("manifest.json is missing");
        return false;
    }
    bool ok = true;
    for (const auto& e : b->entries) {
        if (!e.existed) continue;
        const QString path = b->dir + QLatin1Char('/') + e.stored;
        if (!QFile::exists(path)) {
            ok = false;
            if (problems) *problems << QStringLiteral("Missing: %1").arg(e.stored);
        } else if (FileUtil::sha256File(path) != e.sha256) {
            ok = false;
            if (problems) *problems << QStringLiteral("Checksum mismatch: %1").arg(e.stored);
        }
    }
    return ok;
}

bool BackupManager::restore(int id, QString* error, bool safetyBackup)
{
    const auto b = get(id);
    if (!b) {
        if (error) *error = QStringLiteral("Backup not found");
        return false;
    }
    QStringList problems;
    if (!verify(id, &problems)) {
        if (error) *error = QStringLiteral("Backup failed verification:\n") + problems.join(QLatin1Char('\n'));
        return false;
    }

    if (b->kind == QLatin1String("profiles")) {
        if (!m_profiles) {
            if (error) *error = QStringLiteral("Profile manager unavailable");
            return false;
        }
        if (safetyBackup) backupProfiles(QStringLiteral("Before restoring '%1'").arg(b->label));
        for (const auto& e : b->entries) {
            const QByteArray json = FileUtil::readFile(b->dir + QLatin1Char('/') + e.stored);
            const QString name = QJsonDocument::fromJson(json).object().value(QLatin1String("name")).toString();
            const auto existing = m_profiles->byName(name);
            const auto newId = m_profiles->importProfile(json, error);
            if (!newId) return false;
            if (existing) {
                // Replace the existing profile in place, keeping its id and name.
                const auto imported = m_profiles->get(*newId);
                m_profiles->setData(existing->id, imported->data);
                m_profiles->setModOrder(existing->id, imported->modIds);
                QString ignore;
                m_profiles->remove(*newId, &ignore);
            }
        }
        return true;
    }

    // File backup.
    if (safetyBackup) {
        QStringList current;
        for (const auto& e : b->entries) current << e.original;
        if (!backupFiles(QStringLiteral("Before restoring '%1'").arg(b->label), QStringLiteral("pre-restore"), current, error))
            return false;
    }
    for (const auto& e : b->entries) {
        if (!e.existed) {
            if (QFile::exists(e.original) && !QFile::remove(e.original)) {
                if (error) *error = QStringLiteral("Could not remove %1").arg(e.original);
                return false;
            }
            continue;
        }
        const QByteArray data = FileUtil::readFile(b->dir + QLatin1Char('/') + e.stored);
        if (!FileUtil::writeFileAtomic(e.original, data, error)) return false;
    }
    return true;
}

bool BackupManager::remove(int id, QString* error)
{
    const auto b = get(id);
    if (!b) {
        if (error) *error = QStringLiteral("Backup not found");
        return false;
    }
    if (!FileUtil::isInside(m_root, b->dir)) {
        if (error) *error = QStringLiteral("Refusing to delete a folder outside the backup directory");
        return false;
    }
    QDir(b->dir).removeRecursively();
    m_db.exec(QStringLiteral("DELETE FROM backups WHERE id=?"), {id});
    Q_EMIT changed();
    return true;
}

} // namespace d2cm
