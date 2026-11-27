#pragma once
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace d2cm {

struct ModDependency {
    QString id;
    QString minVersion;   ///< optional
};

/// Contents of a mod's mod.json. See docs/MOD_FORMAT.md.
struct ModManifest {
    QString id;               ///< unique, e.g. "author.rain-weather"
    QString name;
    QString version = QStringLiteral("1.0.0");
    QString category = QStringLiteral("other");
    QString hero;             ///< short hero name for hero categories
    QString description;
    QString author;
    QString gameVersion;      ///< Dota ClientVersion the mod was built/tested for
    QString content = QStringLiteral("content");  ///< folder with loose files
    QString vpk;              ///< OR a packed .vpk relative to the mod folder
    QString updateUrl;        ///< https URL of an update descriptor JSON
    QString changelog;
    QStringList tags;
    QStringList conflicts;    ///< ids this mod cannot be combined with
    QVector<ModDependency> dependencies;
    QStringList previewImages;  ///< relative image paths
    QString previewBefore;      ///< "original" comparison image
    QString previewAfter;       ///< "modified" comparison image

    static ModManifest fromJson(const QJsonObject& o);
    QJsonObject toJson() const;

    /// Returns human readable validation problems (empty = valid).
    QStringList validate() const;

    /// Builds a valid id from arbitrary text ("My Mod!" -> "my-mod").
    static QString makeId(const QString& text);
};

} // namespace d2cm
