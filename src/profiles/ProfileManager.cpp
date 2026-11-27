#include "ProfileManager.h"
#include "core/Database.h"
#include "core/FileUtil.h"
#include "core/SettingsStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlQuery>

namespace d2cm {

namespace {
QString now() { return QDateTime::currentDateTime().toString(Qt::ISODate); }
constexpr const char* kFormat = "d2cm-profile/1";
} // namespace

ProfileManager::ProfileManager(Database& db, SettingsStore& settings, QObject* parent)
    : QObject(parent), m_db(db), m_settings(settings) {}

int ProfileManager::ensureDefault()
{
    if (list().isEmpty()) {
        auto id = create(QStringLiteral("Default"));
        if (id) {
            QJsonObject d;
            d[QLatin1String("optimization")] = QStringLiteral("balanced");
            setData(*id, d);
            setActive(*id);
        }
    }
    if (!get(activeId())) {
        const auto all = list();
        if (!all.isEmpty()) setActive(all.first().id);
    }
    return activeId();
}

QVector<Profile> ProfileManager::list() const
{
    QVector<Profile> out;
    QSqlQuery q(m_db.db());
    q.exec(QStringLiteral("SELECT id FROM profiles ORDER BY name COLLATE NOCASE"));
    QVector<int> ids;
    while (q.next()) ids << q.value(0).toInt();
    for (int id : ids)
        if (auto p = get(id)) out << *p;
    return out;
}

std::optional<Profile> ProfileManager::get(int id) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT id, name, data_json, created_at, updated_at FROM profiles WHERE id=?"));
    q.addBindValue(id);
    if (!q.exec() || !q.next()) return std::nullopt;
    Profile p;
    p.id = q.value(0).toInt();
    p.name = q.value(1).toString();
    p.data = QJsonDocument::fromJson(q.value(2).toString().toUtf8()).object();
    p.created = QDateTime::fromString(q.value(3).toString(), Qt::ISODate);
    p.updated = QDateTime::fromString(q.value(4).toString(), Qt::ISODate);
    QSqlQuery m(m_db.db());
    m.prepare(QStringLiteral("SELECT mod_id FROM profile_mods WHERE profile_id=? ORDER BY priority, mod_id"));
    m.addBindValue(id);
    m.exec();
    while (m.next()) p.modIds << m.value(0).toString();
    return p;
}

std::optional<Profile> ProfileManager::byName(const QString& name) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT id FROM profiles WHERE name=? COLLATE NOCASE"));
    q.addBindValue(name);
    if (q.exec() && q.next()) return get(q.value(0).toInt());
    return std::nullopt;
}

bool ProfileManager::validName(const QString& name, int ignoreId, QString* error) const
{
    const QString n = name.trimmed();
    if (n.isEmpty() || n.size() > 64) {
        if (error) *error = QStringLiteral("Profile name must be 1-64 characters");
        return false;
    }
    if (auto p = byName(n); p && p->id != ignoreId) {
        if (error) *error = QStringLiteral("A profile named '%1' already exists").arg(n);
        return false;
    }
    return true;
}

QString ProfileManager::uniqueName(const QString& base) const
{
    QString n = base.trimmed().left(56);
    if (n.isEmpty()) n = QStringLiteral("Profile");
    if (!byName(n)) return n;
    for (int i = 2;; ++i) {
        const QString c = QStringLiteral("%1 (%2)").arg(n).arg(i);
        if (!byName(c)) return c;
    }
}

std::optional<int> ProfileManager::create(const QString& name, QString* error)
{
    if (!validName(name, -1, error)) return std::nullopt;
    if (!m_db.exec(QStringLiteral("INSERT INTO profiles(name, data_json, created_at, updated_at) VALUES(?, '{}', ?, ?)"),
                   {name.trimmed(), now(), now()}, error))
        return std::nullopt;
    QSqlQuery q(m_db.db());
    q.exec(QStringLiteral("SELECT last_insert_rowid()"));
    q.next();
    Q_EMIT changed();
    return q.value(0).toInt();
}

bool ProfileManager::rename(int id, const QString& name, QString* error)
{
    if (!get(id)) {
        if (error) *error = QStringLiteral("Profile not found");
        return false;
    }
    if (!validName(name, id, error)) return false;
    const bool ok = m_db.exec(QStringLiteral("UPDATE profiles SET name=?, updated_at=? WHERE id=?"),
                              {name.trimmed(), now(), id}, error);
    if (ok) Q_EMIT changed();
    return ok;
}

std::optional<int> ProfileManager::duplicate(int id, const QString& newName, QString* error)
{
    const auto src = get(id);
    if (!src) {
        if (error) *error = QStringLiteral("Profile not found");
        return std::nullopt;
    }
    const auto nid = create(newName, error);
    if (!nid) return std::nullopt;
    setData(*nid, src->data);
    setModOrder(*nid, src->modIds);
    return nid;
}

bool ProfileManager::remove(int id, QString* error)
{
    if (list().size() <= 1) {
        if (error) *error = QStringLiteral("At least one profile must remain");
        return false;
    }
    if (!m_db.exec(QStringLiteral("DELETE FROM profile_mods WHERE profile_id=?"), {id}, error)) return false;
    if (!m_db.exec(QStringLiteral("DELETE FROM profiles WHERE id=?"), {id}, error)) return false;
    if (activeId() == id) {
        const auto all = list();
        if (!all.isEmpty()) setActive(all.first().id);
    }
    Q_EMIT changed();
    return true;
}

bool ProfileManager::setData(int id, const QJsonObject& data)
{
    const bool ok = m_db.exec(QStringLiteral("UPDATE profiles SET data_json=?, updated_at=? WHERE id=?"),
                              {QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)), now(), id});
    if (ok) Q_EMIT changed();
    return ok;
}

int ProfileManager::activeId() const { return m_settings.value(SettingsStore::kActiveProfile, -1).toInt(); }

std::optional<Profile> ProfileManager::active() const { return get(activeId()); }

bool ProfileManager::setActive(int id)
{
    if (!get(id)) return false;
    m_settings.setValue(SettingsStore::kActiveProfile, id);
    Q_EMIT activeChanged(id);
    return true;
}

bool ProfileManager::setModEnabled(int profileId, const QString& modId, bool enabled)
{
    bool ok;
    if (enabled) {
        // New mods get the lowest priority (end of the list).
        QSqlQuery q(m_db.db());
        q.prepare(QStringLiteral("SELECT COALESCE(MAX(priority), -1) + 1 FROM profile_mods WHERE profile_id=?"));
        q.addBindValue(profileId);
        q.exec();
        q.next();
        ok = m_db.exec(QStringLiteral("INSERT OR IGNORE INTO profile_mods(profile_id, mod_id, priority) VALUES(?,?,?)"),
                       {profileId, modId, q.value(0).toInt()});
    } else {
        ok = m_db.exec(QStringLiteral("DELETE FROM profile_mods WHERE profile_id=? AND mod_id=?"), {profileId, modId});
    }
    if (ok) Q_EMIT changed();
    return ok;
}

bool ProfileManager::isModEnabled(int profileId, const QString& modId) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT 1 FROM profile_mods WHERE profile_id=? AND mod_id=?"));
    q.addBindValue(profileId);
    q.addBindValue(modId);
    return q.exec() && q.next();
}

bool ProfileManager::setModOrder(int profileId, const QStringList& orderedIds)
{
    QSqlDatabase d = m_db.db();
    d.transaction();
    bool ok = m_db.exec(QStringLiteral("DELETE FROM profile_mods WHERE profile_id=?"), {profileId});
    for (int i = 0; ok && i < orderedIds.size(); ++i)
        ok = m_db.exec(QStringLiteral("INSERT OR IGNORE INTO profile_mods(profile_id, mod_id, priority) VALUES(?,?,?)"),
                       {profileId, orderedIds[i], i});
    if (!ok) {
        d.rollback();
        return false;
    }
    d.commit();
    Q_EMIT changed();
    return true;
}

QByteArray ProfileManager::exportProfile(int id, const std::function<QString(const QString&)>& versionOf) const
{
    const auto p = get(id);
    if (!p) return {};
    QJsonObject o;
    o[QLatin1String("format")] = QString::fromLatin1(kFormat);
    o[QLatin1String("name")] = p->name;
    o[QLatin1String("data")] = p->data;
    QJsonArray mods;
    for (const QString& m : p->modIds) {
        QJsonObject x;
        x[QLatin1String("id")] = m;
        if (versionOf) x[QLatin1String("version")] = versionOf(m);
        mods.append(x);
    }
    o[QLatin1String("mods")] = mods;
    return QJsonDocument(o).toJson();
}

bool ProfileManager::exportProfileToFile(int id, const QString& path, QString* error,
                                         const std::function<QString(const QString&)>& versionOf) const
{
    const QByteArray d = exportProfile(id, versionOf);
    if (d.isEmpty()) {
        if (error) *error = QStringLiteral("Profile not found");
        return false;
    }
    return FileUtil::writeFileAtomic(path, d, error);
}

std::optional<int> ProfileManager::importProfile(const QByteArray& json, QString* error,
                                                 const std::function<bool(const QString&)>& exists,
                                                 QStringList* missingMods)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    const QJsonObject o = doc.object();
    if (!doc.isObject() || o.value(QLatin1String("format")).toString() != QLatin1String(kFormat)) {
        if (error) *error = QStringLiteral("Not a D2 Cosmetic Manager profile file");
        return std::nullopt;
    }
    const auto id = create(uniqueName(o.value(QLatin1String("name")).toString()), error);
    if (!id) return std::nullopt;
    setData(*id, o.value(QLatin1String("data")).toObject());
    QStringList ids;
    for (const QJsonValue& v : o.value(QLatin1String("mods")).toArray()) {
        const QString mid = v.toObject().value(QLatin1String("id")).toString();
        if (mid.isEmpty()) continue;
        if (exists && !exists(mid)) {
            if (missingMods) *missingMods << mid;
            continue;
        }
        ids << mid;
    }
    setModOrder(*id, ids);
    return id;
}

} // namespace d2cm
