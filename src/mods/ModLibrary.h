#pragma once
#include "ModManifest.h"

#include <QDateTime>
#include <QObject>
#include <QVector>
#include <optional>

class QSqlQuery;

namespace d2cm {
class Database;

struct ModFile {
    QString path;   ///< normalised resource path inside the game file system
    qint64 size = 0;
    quint32 crc = 0;
};

/// A mod version stored in the local library.
struct ModRecord {
    ModManifest manifest;
    QString installDir;          ///< library/<id>/<version>
    QDateTime importedAt;
    int fileCount = 0;
    qint64 totalSize = 0;
    bool favorite = false;

    QString id() const { return manifest.id; }
    QString contentRoot() const;        ///< absolute folder with loose files (if any)
    QString vpkPath() const;            ///< absolute packed archive (if any)
    QStringList previewImagePaths() const;
    QString absolute(const QString& rel) const;
};

/// The isolated local mod library.
///
/// Mods are copied into AppPaths::library()/<id>/<version>/ when imported and
/// indexed into SQLite. Several versions of a mod can be kept side by side;
/// one of them is "active". The library never touches the game folder.
class ModLibrary : public QObject {
    Q_OBJECT
public:
    explicit ModLibrary(Database& db, QString libraryRoot, QObject* parent = nullptr);

    /// Active version of every mod, sorted by name.
    QVector<ModRecord> list() const;
    std::optional<ModRecord> get(const QString& id) const;
    std::optional<ModRecord> get(const QString& id, const QString& version) const;
    QStringList versions(const QString& id) const;   ///< newest first
    QString activeVersion(const QString& id) const;
    bool setActiveVersion(const QString& id, const QString& version);

    /// Imports a folder that contains mod.json (and content/ or a .vpk).
    std::optional<QString> importFolder(const QString& folder, QString* error = nullptr);
    /// Imports a bare .vpk; metadata is generated and can be edited later.
    std::optional<QString> importVpk(const QString& vpkFile, const ModManifest& meta, QString* error = nullptr);

    bool updateMetadata(const ModManifest& manifest, QString* error = nullptr);
    bool remove(const QString& id, QString* error = nullptr);
    bool removeVersion(const QString& id, const QString& version, QString* error = nullptr);

    QVector<ModFile> files(const QString& id) const;   ///< files of the active version
    QVector<ModFile> files(const QString& id, const QString& version) const;
    QByteArray readFile(const ModRecord& rec, const QString& resourcePath, QString* error = nullptr) const;

    bool isFavorite(const QString& id) const;
    void setFavorite(const QString& id, bool fav);

    int count() const;
    QString root() const { return m_root; }

    /// Exports one mod version as a self-contained folder (mod.json + data).
    bool exportMod(const QString& id, const QString& targetDir, QString* error = nullptr) const;

Q_SIGNALS:
    void changed();

private:
    std::optional<QString> registerVersion(const ModManifest& m, const QString& dir, QString* error);
    QVector<ModFile> indexFiles(const ModRecord& rec, QString* error) const;
    ModRecord fromRow(const QSqlQuery& q) const;

    Database& m_db;
    QString m_root;
};

} // namespace d2cm
