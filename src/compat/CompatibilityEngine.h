#pragma once
#include "mods/ModLibrary.h"

#include <QHash>
#include <QSet>
#include <QVector>

namespace d2cm {

enum class CompatStatus {
    Compatible = 0,     ///< no problem detected (NOT a safety guarantee)
    Unknown,            ///< not enough information (e.g. no target game version)
    Outdated,
    Conflict,
    MissingDependency,
    Unsafe,             ///< unsafe or unsupported content
};

struct CompatIssue {
    CompatStatus status = CompatStatus::Unknown;
    bool advisory = false;   ///< informational only; does not change the mod's status
    QString title;
    QString explanation;
    QString relatedMod;
    QStringList paths;       ///< affected resource paths (capped)
};

struct ModCompat {
    QString modId;
    QString modName;
    CompatStatus status = CompatStatus::Compatible;
    QVector<CompatIssue> issues;
};

struct CompatReport {
    QString gameVersion;
    QVector<ModCompat> mods;
    int countWith(CompatStatus s) const;
    CompatStatus worst() const;
    QString toText() const;
    QString toHtml() const;
    QByteArray toJson() const;
};

/// Rule-based compatibility analysis of a set of enabled mods.
///
/// It inspects metadata and resource paths only. It cannot prove that a
/// mod is allowed by Valve or that it will never cause account action:
/// "Compatible" means "no problem detected by these rules".
class CompatibilityEngine {
public:
    explicit CompatibilityEngine(const ModLibrary& lib) : m_lib(lib) {}

    /// Paths present in the game's own VPK (optional; enables "replaces
    /// nothing in the current game" detection).
    void setGamePaths(QSet<QString> paths) { m_gamePaths = std::move(paths); }
    void setGameVersion(const QString& v) { m_gameVersion = v; }

    /// @p enabled is in priority order (first wins on conflicts).
    CompatReport analyze(const QVector<ModRecord>& enabled) const;

    /// Re-hashes a mod's files and compares them to the index recorded at import.
    CompatIssue verifyIntegrity(const ModRecord& rec, bool* ok) const;

    static QString statusLabel(CompatStatus s);       ///< translated
    static QString statusId(CompatStatus s);          ///< stable string
    static QString statusColor(CompatStatus s);       ///< hex colour for UI

    /// Path-based unsafe content rule. Returns an empty title when the path is fine.
    static CompatIssue classifyPath(const QString& resourcePath);

private:
    const ModLibrary& m_lib;
    QSet<QString> m_gamePaths;
    QString m_gameVersion;
};

} // namespace d2cm
