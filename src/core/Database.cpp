#include "Database.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>

namespace d2cm {

namespace {
// Each entry upgrades the schema from index -> index+1.
const char* const kMigrations[] = {
    // v0 -> v1: initial schema
    R"SQL(
CREATE TABLE IF NOT EXISTS settings (
    key   TEXT PRIMARY KEY,
    value TEXT
);
CREATE TABLE IF NOT EXISTS mods (
    id            TEXT NOT NULL,
    version       TEXT NOT NULL,
    name          TEXT NOT NULL,
    category      TEXT NOT NULL,
    hero          TEXT,
    description   TEXT,
    author        TEXT,
    manifest_json TEXT NOT NULL,
    install_dir   TEXT NOT NULL,
    imported_at   TEXT NOT NULL,
    file_count    INTEGER NOT NULL DEFAULT 0,
    total_size    INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (id, version)
);
CREATE TABLE IF NOT EXISTS mod_active (
    mod_id  TEXT PRIMARY KEY,
    version TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS mod_files (
    mod_id  TEXT NOT NULL,
    version TEXT NOT NULL,
    path    TEXT NOT NULL,
    size    INTEGER NOT NULL,
    crc     INTEGER NOT NULL,
    PRIMARY KEY (mod_id, version, path)
);
CREATE INDEX IF NOT EXISTS idx_mod_files_path ON mod_files(path);
CREATE TABLE IF NOT EXISTS favorites (
    mod_id TEXT PRIMARY KEY
);
CREATE TABLE IF NOT EXISTS profiles (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    name       TEXT NOT NULL UNIQUE,
    data_json  TEXT NOT NULL DEFAULT '{}',
    created_at TEXT NOT NULL,
    updated_at TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS profile_mods (
    profile_id INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    mod_id     TEXT NOT NULL,
    priority   INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (profile_id, mod_id)
);
CREATE TABLE IF NOT EXISTS benchmarks (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    created_at  TEXT NOT NULL,
    label       TEXT NOT NULL,
    profile     TEXT,
    source      TEXT NOT NULL,
    frames      INTEGER NOT NULL,
    duration_s  REAL NOT NULL,
    avg_fps     REAL NOT NULL,
    min_fps     REAL NOT NULL,
    max_fps     REAL NOT NULL,
    p1_low      REAL NOT NULL,
    p01_low     REAL NOT NULL,
    avg_ft      REAL NOT NULL,
    p99_ft      REAL NOT NULL,
    stdev_ft    REAL NOT NULL,
    samples     BLOB
);
CREATE TABLE IF NOT EXISTS backups (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    created_at TEXT NOT NULL,
    label      TEXT NOT NULL,
    kind       TEXT NOT NULL,
    dir        TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS game_versions (
    version    TEXT PRIMARY KEY,
    first_seen TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS update_history (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    created_at TEXT NOT NULL,
    version    TEXT NOT NULL,
    file       TEXT NOT NULL,
    sha256     TEXT NOT NULL,
    status     TEXT NOT NULL
);
)SQL",
};
} // namespace

Database::Database(QString connectionName) : m_name(std::move(connectionName)) {}

Database::~Database() { close(); }

bool Database::open(const QString& path, QString* error)
{
    close();
    QSqlDatabase d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
    d.setDatabaseName(path);
    if (!d.open()) {
        if (error) *error = d.lastError().text();
        qCritical() << "Database open failed:" << d.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    return migrate(error);
}

void Database::close()
{
    if (QSqlDatabase::contains(m_name)) {
        {
            QSqlDatabase d = QSqlDatabase::database(m_name, false);
            if (d.isOpen()) d.close();
        }
        QSqlDatabase::removeDatabase(m_name);
    }
}

bool Database::isOpen() const
{
    return QSqlDatabase::contains(m_name) && QSqlDatabase::database(m_name, false).isOpen();
}

QSqlDatabase Database::db() const { return QSqlDatabase::database(m_name, false); }

int Database::schemaVersion() const
{
    QSqlQuery q(db());
    if (q.exec(QStringLiteral("PRAGMA user_version")) && q.next()) return q.value(0).toInt();
    return -1;
}

bool Database::exec(const QString& sql, const QVariantList& binds, QString* error)
{
    QSqlQuery q(db());
    if (!q.prepare(sql)) {
        if (error) *error = q.lastError().text();
        qWarning() << "SQL prepare failed:" << q.lastError().text() << sql;
        return false;
    }
    for (const QVariant& b : binds) q.addBindValue(b);
    if (!q.exec()) {
        if (error) *error = q.lastError().text();
        qWarning() << "SQL exec failed:" << q.lastError().text() << sql;
        return false;
    }
    return true;
}

bool Database::migrate(QString* error)
{
    int current = schemaVersion();
    constexpr int count = int(sizeof(kMigrations) / sizeof(kMigrations[0]));
    static_assert(count == kSchemaVersion, "migration list must match kSchemaVersion");
    QSqlDatabase d = db();
    while (current < count) {
        d.transaction();
        const QStringList statements = QString::fromUtf8(kMigrations[current])
                                           .split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const QString& s : statements) {
            if (s.trimmed().isEmpty()) continue;
            QSqlQuery q(d);
            if (!q.exec(s)) {
                if (error) *error = q.lastError().text();
                qCritical() << "Migration" << current << "failed:" << q.lastError().text();
                d.rollback();
                return false;
            }
        }
        QSqlQuery v(d);
        v.exec(QStringLiteral("PRAGMA user_version = %1").arg(current + 1));
        d.commit();
        ++current;
    }
    return true;
}

} // namespace d2cm
