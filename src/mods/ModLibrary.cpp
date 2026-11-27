#include "ModLibrary.h"
#include "core/Database.h"
#include "core/FileUtil.h"
#include "core/SemVer.h"
#include "vpk/Crc32.h"
#include "vpk/VpkArchive.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSqlQuery>
#include <algorithm>

namespace d2cm {

QString ModRecord::absolute(const QString& rel) const
{
    return rel.isEmpty() ? QString() : QDir::cleanPath(installDir + QLatin1Char('/') + rel);
}
QString ModRecord::contentRoot() const { return manifest.vpk.isEmpty() ? absolute(manifest.content) : QString(); }
QString ModRecord::vpkPath() const { return absolute(manifest.vpk); }

QStringList ModRecord::previewImagePaths() const
{
    QStringList out;
    for (const QString& p : manifest.previewImages)
        if (QFile::exists(absolute(p))) out << absolute(p);
    for (const QString& p : {manifest.previewAfter, manifest.previewBefore})
        if (!p.isEmpty() && QFile::exists(absolute(p)) && !out.contains(absolute(p))) out << absolute(p);
    return out;
}

ModLibrary::ModLibrary(Database& db, QString libraryRoot, QObject* parent)
    : QObject(parent), m_db(db), m_root(std::move(libraryRoot))
{
    QDir().mkpath(m_root);
}

ModRecord ModLibrary::fromRow(const QSqlQuery& q) const
{
    ModRecord r;
    r.manifest = ModManifest::fromJson(QJsonDocument::fromJson(q.value(0).toString().toUtf8()).object());
    r.installDir = q.value(1).toString();
    r.importedAt = QDateTime::fromString(q.value(2).toString(), Qt::ISODate);
    r.fileCount = q.value(3).toInt();
    r.totalSize = q.value(4).toLongLong();
    r.favorite = q.value(5).toBool();
    return r;
}

static const char* kSelect =
    "SELECT m.manifest_json, m.install_dir, m.imported_at, m.file_count, m.total_size, "
    "(f.mod_id IS NOT NULL) FROM mods m LEFT JOIN favorites f ON f.mod_id = m.id ";

QVector<ModRecord> ModLibrary::list() const
{
    QVector<ModRecord> out;
    QSqlQuery q(m_db.db());
    q.exec(QString::fromLatin1(kSelect) +
           QStringLiteral("JOIN mod_active a ON a.mod_id = m.id AND a.version = m.version"));
    while (q.next()) out.push_back(fromRow(q));
    std::sort(out.begin(), out.end(), [](const ModRecord& a, const ModRecord& b) {
        return a.manifest.name.localeAwareCompare(b.manifest.name) < 0;
    });
    return out;
}

std::optional<ModRecord> ModLibrary::get(const QString& id) const
{
    const QString v = activeVersion(id);
    if (v.isEmpty()) return std::nullopt;
    return get(id, v);
}

std::optional<ModRecord> ModLibrary::get(const QString& id, const QString& version) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QString::fromLatin1(kSelect) + QStringLiteral("WHERE m.id = ? AND m.version = ?"));
    q.addBindValue(id);
    q.addBindValue(version);
    if (q.exec() && q.next()) return fromRow(q);
    return std::nullopt;
}

QStringList ModLibrary::versions(const QString& id) const
{
    QStringList out;
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT version FROM mods WHERE id = ?"));
    q.addBindValue(id);
    q.exec();
    while (q.next()) out << q.value(0).toString();
    std::sort(out.begin(), out.end(), [](const QString& a, const QString& b) {
        return SemVer::parse(b) < SemVer::parse(a);
    });
    return out;
}

QString ModLibrary::activeVersion(const QString& id) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT version FROM mod_active WHERE mod_id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) return q.value(0).toString();
    return {};
}

bool ModLibrary::setActiveVersion(const QString& id, const QString& version)
{
    if (!get(id, version)) return false;
    const bool ok = m_db.exec(QStringLiteral("INSERT INTO mod_active(mod_id, version) VALUES(?, ?) "
                                             "ON CONFLICT(mod_id) DO UPDATE SET version = excluded.version"),
                              {id, version});
    if (ok) Q_EMIT changed();
    return ok;
}

int ModLibrary::count() const
{
    QSqlQuery q(m_db.db());
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM mod_active")) && q.next()) return q.value(0).toInt();
    return 0;
}

QVector<ModFile> ModLibrary::indexFiles(const ModRecord& rec, QString* error) const
{
    QVector<ModFile> out;
    if (!rec.manifest.vpk.isEmpty()) {
        VpkArchive vpk;
        if (!vpk.open(rec.vpkPath(), error)) return {};
        for (const auto& e : vpk.entries()) out.push_back({e.path, e.totalSize(), e.crc});
        return out;
    }
    const QString root = rec.contentRoot();
    if (!QDir(root).exists()) {
        if (error) *error = QStringLiteral("Content folder '%1' does not exist").arg(rec.manifest.content);
        return {};
    }
    for (const QString& rel : FileUtil::listFilesRecursive(root)) {
        bool ok = false;
        const QByteArray d = FileUtil::readFile(root + QLatin1Char('/') + rel, &ok);
        if (!ok) {
            if (error) *error = QStringLiteral("Cannot read %1").arg(rel);
            return {};
        }
        out.push_back({FileUtil::normalizeResourcePath(rel), d.size(), Crc32::of(d)});
    }
    return out;
}

std::optional<QString> ModLibrary::registerVersion(const ModManifest& m, const QString& dir, QString* error)
{
    ModRecord rec;
    rec.manifest = m;
    rec.installDir = dir;
    const QVector<ModFile> fl = indexFiles(rec, error);
    if (fl.isEmpty()) {
        if (error && error->isEmpty()) *error = QStringLiteral("The mod does not contain any files");
        return std::nullopt;
    }
    qint64 total = 0;
    for (const auto& f : fl) total += f.size;

    QSqlDatabase d = m_db.db();
    d.transaction();
    bool ok = m_db.exec(
        QStringLiteral("INSERT INTO mods(id, version, name, category, hero, description, author, manifest_json, "
                       "install_dir, imported_at, file_count, total_size) VALUES(?,?,?,?,?,?,?,?,?,?,?,?)"),
        {m.id, m.version, m.name, m.category, m.hero, m.description, m.author,
         QString::fromUtf8(QJsonDocument(m.toJson()).toJson(QJsonDocument::Compact)), dir,
         QDateTime::currentDateTime().toString(Qt::ISODate), int(fl.size()), total},
        error);
    QSqlQuery ins(d);
    ins.prepare(QStringLiteral("INSERT OR REPLACE INTO mod_files(mod_id, version, path, size, crc) VALUES(?,?,?,?,?)"));
    for (const auto& f : fl) {
        if (!ok) break;
        ins.addBindValue(m.id);
        ins.addBindValue(m.version);
        ins.addBindValue(f.path);
        ins.addBindValue(f.size);
        ins.addBindValue(qint64(f.crc));
        ok = ins.exec();
    }
    // Activate if first version or newer than the active one.
    const QString active = activeVersion(m.id);
    if (ok && (active.isEmpty() || SemVer::parse(active) < SemVer::parse(m.version)))
        ok = m_db.exec(QStringLiteral("INSERT INTO mod_active(mod_id, version) VALUES(?, ?) "
                                      "ON CONFLICT(mod_id) DO UPDATE SET version = excluded.version"),
                       {m.id, m.version}, error);
    if (!ok) {
        d.rollback();
        return std::nullopt;
    }
    d.commit();
    Q_EMIT changed();
    return m.id;
}

std::optional<QString> ModLibrary::importFolder(const QString& folder, QString* error)
{
    bool ok = false;
    const QByteArray json = FileUtil::readFile(folder + QStringLiteral("/mod.json"), &ok);
    if (!ok) {
        if (error) *error = QStringLiteral("mod.json not found in the selected folder");
        return std::nullopt;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (!doc.isObject()) {
        if (error) *error = QStringLiteral("mod.json is not valid JSON: %1").arg(pe.errorString());
        return std::nullopt;
    }
    const ModManifest m = ModManifest::fromJson(doc.object());
    const QStringList problems = m.validate();
    if (!problems.isEmpty()) {
        if (error) *error = QStringLiteral("mod.json is invalid:\n- ") + problems.join(QStringLiteral("\n- "));
        return std::nullopt;
    }
    if (get(m.id, m.version)) {
        if (error) *error = QStringLiteral("%1 version %2 is already in the library").arg(m.id, m.version);
        return std::nullopt;
    }
    const QString dest = m_root + QLatin1Char('/') + m.id + QLatin1Char('/') + FileUtil::sanitizeFileName(m.version);
    QDir(dest).removeRecursively();
    if (!FileUtil::copyTree(folder, dest, error)) {
        QDir(dest).removeRecursively();
        return std::nullopt;
    }
    auto res = registerVersion(m, dest, error);
    if (!res) QDir(dest).removeRecursively();
    return res;
}

std::optional<QString> ModLibrary::importVpk(const QString& vpkFile, const ModManifest& meta, QString* error)
{
    ModManifest m = meta;
    if (m.id.isEmpty()) m.id = ModManifest::makeId(QFileInfo(vpkFile).completeBaseName());
    if (m.name.isEmpty()) m.name = QFileInfo(vpkFile).completeBaseName();
    m.vpk = QStringLiteral("data/") + FileUtil::sanitizeFileName(QFileInfo(vpkFile).fileName());
    if (!m.vpk.endsWith(QLatin1String(".vpk"), Qt::CaseInsensitive)) m.vpk += QStringLiteral(".vpk");
    const QStringList problems = m.validate();
    if (!problems.isEmpty()) {
        if (error) *error = problems.join(QLatin1Char('\n'));
        return std::nullopt;
    }
    {
        VpkArchive probe;
        if (!probe.open(vpkFile, error)) return std::nullopt;
        if (probe.archiveCount() > 0) {
            if (error) *error = QStringLiteral("Multi-chunk archives (_dir.vpk + _000.vpk) cannot be imported as a mod");
            return std::nullopt;
        }
    }
    if (get(m.id, m.version)) {
        if (error) *error = QStringLiteral("%1 version %2 is already in the library").arg(m.id, m.version);
        return std::nullopt;
    }
    const QString dest = m_root + QLatin1Char('/') + m.id + QLatin1Char('/') + FileUtil::sanitizeFileName(m.version);
    QDir(dest).removeRecursively();
    QDir().mkpath(dest + QStringLiteral("/data"));
    if (!QFile::copy(vpkFile, dest + QLatin1Char('/') + m.vpk)) {
        if (error) *error = QStringLiteral("Failed to copy the archive into the library");
        return std::nullopt;
    }
    FileUtil::writeFileAtomic(dest + QStringLiteral("/mod.json"), QJsonDocument(m.toJson()).toJson());
    auto res = registerVersion(m, dest, error);
    if (!res) QDir(dest).removeRecursively();
    return res;
}

bool ModLibrary::updateMetadata(const ModManifest& manifest, QString* error)
{
    auto rec = get(manifest.id, manifest.version);
    if (!rec) {
        if (error) *error = QStringLiteral("Mod not found");
        return false;
    }
    ModManifest m = manifest;
    m.vpk = rec->manifest.vpk;          // storage layout cannot be edited
    m.content = rec->manifest.content;
    const QStringList problems = m.validate();
    if (!problems.isEmpty()) {
        if (error) *error = problems.join(QLatin1Char('\n'));
        return false;
    }
    const QByteArray json = QJsonDocument(m.toJson()).toJson();
    if (!FileUtil::writeFileAtomic(rec->installDir + QStringLiteral("/mod.json"), json, error)) return false;
    const bool ok = m_db.exec(
        QStringLiteral("UPDATE mods SET name=?, category=?, hero=?, description=?, author=?, manifest_json=? "
                       "WHERE id=? AND version=?"),
        {m.name, m.category, m.hero, m.description, m.author,
         QString::fromUtf8(QJsonDocument(m.toJson()).toJson(QJsonDocument::Compact)), m.id, m.version},
        error);
    if (ok) Q_EMIT changed();
    return ok;
}

bool ModLibrary::removeVersion(const QString& id, const QString& version, QString* error)
{
    auto rec = get(id, version);
    if (!rec) {
        if (error) *error = QStringLiteral("Mod version not found");
        return false;
    }
    if (!FileUtil::isInside(m_root, rec->installDir)) {
        if (error) *error = QStringLiteral("Refusing to delete a folder outside the library");
        return false;
    }
    QSqlDatabase d = m_db.db();
    d.transaction();
    m_db.exec(QStringLiteral("DELETE FROM mod_files WHERE mod_id=? AND version=?"), {id, version});
    m_db.exec(QStringLiteral("DELETE FROM mods WHERE id=? AND version=?"), {id, version});
    const QStringList left = versions(id);
    if (left.isEmpty()) {
        m_db.exec(QStringLiteral("DELETE FROM mod_active WHERE mod_id=?"), {id});
        m_db.exec(QStringLiteral("DELETE FROM favorites WHERE mod_id=?"), {id});
        m_db.exec(QStringLiteral("DELETE FROM profile_mods WHERE mod_id=?"), {id});
    } else if (activeVersion(id) == version) {
        m_db.exec(QStringLiteral("UPDATE mod_active SET version=? WHERE mod_id=?"), {left.first(), id});
    }
    d.commit();
    QDir(rec->installDir).removeRecursively();
    if (versions(id).isEmpty()) QDir(m_root + QLatin1Char('/') + id).removeRecursively();
    Q_EMIT changed();
    return true;
}

bool ModLibrary::remove(const QString& id, QString* error)
{
    const QStringList vs = versions(id);
    if (vs.isEmpty()) {
        if (error) *error = QStringLiteral("Mod not found");
        return false;
    }
    for (const QString& v : vs)
        if (!removeVersion(id, v, error)) return false;
    return true;
}

QVector<ModFile> ModLibrary::files(const QString& id) const { return files(id, activeVersion(id)); }

QVector<ModFile> ModLibrary::files(const QString& id, const QString& version) const
{
    QVector<ModFile> out;
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT path, size, crc FROM mod_files WHERE mod_id=? AND version=? ORDER BY path"));
    q.addBindValue(id);
    q.addBindValue(version);
    q.exec();
    while (q.next()) out.push_back({q.value(0).toString(), q.value(1).toLongLong(), quint32(q.value(2).toLongLong())});
    return out;
}

QByteArray ModLibrary::readFile(const ModRecord& rec, const QString& resourcePath, QString* error) const
{
    const QString p = FileUtil::normalizeResourcePath(resourcePath);
    if (!rec.manifest.vpk.isEmpty()) {
        VpkArchive vpk;
        if (!vpk.open(rec.vpkPath(), error)) return {};
        const VpkEntry* e = vpk.find(p);
        if (!e) {
            if (error) *error = QStringLiteral("%1 not found in archive").arg(p);
            return {};
        }
        return vpk.read(*e, error);
    }
    // Loose files: on-disk names may differ in case from the normalised path.
    const QString root = rec.contentRoot();
    for (const QString& rel : FileUtil::listFilesRecursive(root))
        if (FileUtil::normalizeResourcePath(rel) == p) return FileUtil::readFile(root + QLatin1Char('/') + rel);
    if (error) *error = QStringLiteral("%1 not found").arg(p);
    return {};
}

bool ModLibrary::isFavorite(const QString& id) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT 1 FROM favorites WHERE mod_id=?"));
    q.addBindValue(id);
    return q.exec() && q.next();
}

void ModLibrary::setFavorite(const QString& id, bool fav)
{
    if (fav) m_db.exec(QStringLiteral("INSERT OR IGNORE INTO favorites(mod_id) VALUES(?)"), {id});
    else m_db.exec(QStringLiteral("DELETE FROM favorites WHERE mod_id=?"), {id});
    Q_EMIT changed();
}

bool ModLibrary::exportMod(const QString& id, const QString& targetDir, QString* error) const
{
    auto rec = get(id);
    if (!rec) {
        if (error) *error = QStringLiteral("Mod not found");
        return false;
    }
    const QString dest = targetDir + QLatin1Char('/') + id + QLatin1Char('-') + FileUtil::sanitizeFileName(rec->manifest.version);
    return FileUtil::copyTree(rec->installDir, dest, error);
}

} // namespace d2cm
