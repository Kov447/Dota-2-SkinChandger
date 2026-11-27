#pragma once
#include <QSqlDatabase>
#include <QString>
#include <QVariant>
#include <QVariantList>

namespace d2cm {

/// Thin owner of the application's SQLite connection plus a versioned
/// schema migrator. All modules share the same named connection.
class Database {
public:
    explicit Database(QString connectionName = QStringLiteral("d2cm"));
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    /// Opens (or creates) the database at @p path and applies migrations.
    bool open(const QString& path, QString* error = nullptr);
    void close();
    bool isOpen() const;

    QSqlDatabase db() const;
    int schemaVersion() const;

    /// Executes a statement with positional bindings. Logs and returns false on error.
    bool exec(const QString& sql, const QVariantList& binds = {}, QString* error = nullptr);

    static constexpr int kSchemaVersion = 1;

private:
    bool migrate(QString* error);
    QString m_name;
};

} // namespace d2cm
