#include "CompatibilityEngine.h"
#include "core/I18n.h"
#include "core/SemVer.h"
#include "vpk/Crc32.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>

namespace d2cm {

namespace {
constexpr int kMaxPaths = 25;

int compareGameVersions(const QString& a, const QString& b)
{
    bool okA = false, okB = false;
    const qlonglong x = a.toLongLong(&okA), y = b.toLongLong(&okB);
    if (okA && okB) return x < y ? -1 : (x > y ? 1 : 0);
    return SemVer::parse(a).compare(SemVer::parse(b));
}

void addPath(CompatIssue& i, const QString& p)
{
    if (i.paths.size() < kMaxPaths) i.paths << p;
}

QString esc(const QString& s) { return s.toHtmlEscaped(); }
} // namespace

QString CompatibilityEngine::statusLabel(CompatStatus s)
{
    switch (s) {
    case CompatStatus::Compatible: return T("Compatible");
    case CompatStatus::Unknown: return T("Unknown compatibility");
    case CompatStatus::Outdated: return T("Outdated");
    case CompatStatus::Conflict: return T("Conflict detected");
    case CompatStatus::MissingDependency: return T("Missing dependency");
    case CompatStatus::Unsafe: return T("Unsafe or unsupported");
    }
    return {};
}

QString CompatibilityEngine::statusId(CompatStatus s)
{
    switch (s) {
    case CompatStatus::Compatible: return QStringLiteral("compatible");
    case CompatStatus::Unknown: return QStringLiteral("unknown");
    case CompatStatus::Outdated: return QStringLiteral("outdated");
    case CompatStatus::Conflict: return QStringLiteral("conflict");
    case CompatStatus::MissingDependency: return QStringLiteral("missing_dependency");
    case CompatStatus::Unsafe: return QStringLiteral("unsafe");
    }
    return {};
}

QString CompatibilityEngine::statusColor(CompatStatus s)
{
    switch (s) {
    case CompatStatus::Compatible: return QStringLiteral("#3ecf8e");
    case CompatStatus::Unknown: return QStringLiteral("#8b93a7");
    case CompatStatus::Outdated: return QStringLiteral("#f5a524");
    case CompatStatus::Conflict: return QStringLiteral("#f97316");
    case CompatStatus::MissingDependency: return QStringLiteral("#e879f9");
    case CompatStatus::Unsafe: return QStringLiteral("#f43f5e");
    }
    return QStringLiteral("#8b93a7");
}

CompatIssue CompatibilityEngine::classifyPath(const QString& path)
{
    CompatIssue i;
    i.status = CompatStatus::Unsafe;
    const QString p = path.toLower();
    static const QRegularExpression binary(QStringLiteral(R"(\.(dll|exe|so|dylib|bat|cmd|ps1|vbs|sys)$)"));
    if (binary.match(p).hasMatch()) {
        i.title = T("Contains executable code");
        i.explanation = T("Cosmetic resources never need executables or libraries. Native code inside a mod could "
                          "be loaded by the game or run on your PC, which is both a security risk and a likely "
                          "anti-cheat violation.");
    } else if (p.endsWith(QLatin1String("gameinfo.gi")) || p.contains(QLatin1String("gameinfo_branchspecific")) ||
               p.endsWith(QLatin1String("dota.signatures")) || p.endsWith(QLatin1String("steam.inf"))) {
        i.title = T("Modifies the game's file system configuration");
        i.explanation = T("gameinfo / signature files control which content Dota 2 loads and how it is verified. "
                          "Changing them is not documented or permitted by Valve and is a common trait of tools "
                          "that Valve has taken action against.");
    } else if (p.startsWith(QLatin1String("scripts/items/"))) {
        i.title = T("Edits the item schema");
        i.explanation = T("Replacing items_game.txt is how skin changers unlock cosmetics the account does not own. "
                          "Valve has acted against tools that do this. Use items you own via the in-game "
                          "Armory instead.");
    } else if (p.startsWith(QLatin1String("scripts/npc/")) || p.startsWith(QLatin1String("scripts/vscripts/")) ||
               p.endsWith(QLatin1String(".lua")) || p.endsWith(QLatin1String(".vjs_c")) ||
               p.endsWith(QLatin1String(".js")) || p.endsWith(QLatin1String(".vts_c"))) {
        i.title = T("Changes gameplay data or scripts");
        i.explanation = T("Hero/ability data and UI scripts affect game logic or can automate actions. That goes "
                          "beyond cosmetics and can be treated as cheating.");
    } else if (p.startsWith(QLatin1String("cfg/")) || p.endsWith(QLatin1String(".cfg"))) {
        i.title = T("Ships console configuration");
        i.explanation = T("Config files inside mods can set console variables or bindings without your knowledge. "
                          "Manage your own configs from the Performance page instead.");
    } else if (p.startsWith(QLatin1String("maps/"))) {
        i.title = T("Modifies map data");
        i.explanation = T("Changing map files can alter visibility (trees, fog, cliffs) and give an unfair "
                          "advantage. Map replacements are treated as unsupported.");
    } else {
        i.title.clear();
    }
    return i;
}

CompatReport CompatibilityEngine::analyze(const QVector<ModRecord>& enabled) const
{
    CompatReport report;
    report.gameVersion = m_gameVersion;

    QHash<QString, int> enabledIndex;
    for (int i = 0; i < enabled.size(); ++i) enabledIndex.insert(enabled[i].id(), i);

    // path -> list of (mod index, crc)
    QHash<QString, QVector<QPair<int, quint32>>> owners;
    QVector<QVector<ModFile>> filesOf(enabled.size());
    for (int i = 0; i < enabled.size(); ++i) {
        filesOf[i] = m_lib.files(enabled[i].id(), enabled[i].manifest.version);
        for (const ModFile& f : filesOf[i]) owners[f.path].push_back({i, f.crc});
    }

    for (int i = 0; i < enabled.size(); ++i) {
        const ModRecord& rec = enabled[i];
        const ModManifest& m = rec.manifest;
        ModCompat mc;
        mc.modId = m.id;
        mc.modName = m.name;

        // 1. Unsafe content (grouped by rule title)
        QHash<QString, CompatIssue> unsafe;
        for (const ModFile& f : filesOf[i]) {
            CompatIssue c = classifyPath(f.path);
            if (c.title.isEmpty()) continue;
            auto it = unsafe.find(c.title);
            if (it == unsafe.end()) it = unsafe.insert(c.title, c);
            addPath(*it, f.path);
        }
        for (const CompatIssue& c : unsafe) mc.issues << c;

        // 2. Declared conflicts
        for (int j = 0; j < enabled.size(); ++j) {
            if (j == i) continue;
            const ModManifest& o = enabled[j].manifest;
            if (m.conflicts.contains(o.id) || o.conflicts.contains(m.id)) {
                CompatIssue c;
                c.status = CompatStatus::Conflict;
                c.relatedMod = o.id;
                c.title = T("Declared incompatible with %1").arg(o.name);
                c.explanation = T("One of the two mods lists the other as incompatible. Enable only one of them.");
                mc.issues << c;
            }
        }

        // 3. Shared resource paths
        QHash<int, CompatIssue> overlap, duplicates;
        for (const ModFile& f : filesOf[i]) {
            for (const auto& [j, crc] : owners.value(f.path)) {
                if (j == i) continue;
                QHash<int, CompatIssue>& bucket = crc == f.crc ? duplicates : overlap;
                auto it = bucket.find(j);
                if (it == bucket.end()) {
                    CompatIssue c;
                    c.relatedMod = enabled[j].id();
                    if (crc == f.crc) {
                        c.status = CompatStatus::Compatible;
                        c.advisory = true;
                        c.title = T("Duplicate files shared with %1").arg(enabled[j].manifest.name);
                        c.explanation = T("Both mods ship identical copies of these files. This is harmless but "
                                          "usually means one mod bundles the other.");
                    } else {
                        c.status = CompatStatus::Conflict;
                        c.title = T("Overlaps with %1").arg(enabled[j].manifest.name);
                        c.explanation = (j < i)
                            ? T("Both mods replace the same resources with different content. %1 has higher "
                                "priority, so this mod's version of these files will NOT be used.").arg(enabled[j].manifest.name)
                            : T("Both mods replace the same resources with different content. This mod has higher "
                                "priority and overrides %1 for these files.").arg(enabled[j].manifest.name);
                    }
                    it = bucket.insert(j, c);
                }
                addPath(*it, f.path);
            }
        }
        for (const CompatIssue& c : overlap) mc.issues << c;
        for (const CompatIssue& c : duplicates) mc.issues << c;

        // 4. Dependencies
        for (const ModDependency& d : m.dependencies) {
            CompatIssue c;
            c.status = CompatStatus::MissingDependency;
            c.relatedMod = d.id;
            const auto dep = m_lib.get(d.id);
            if (!dep) {
                c.title = T("Requires %1").arg(d.id);
                c.explanation = T("This mod depends on '%1', which is not in your library. Import it first.").arg(d.id);
                mc.issues << c;
                continue;
            }
            if (!d.minVersion.isEmpty() && SemVer::parse(dep->manifest.version) < SemVer::parse(d.minVersion)) {
                c.title = T("Requires %1 %2 or newer").arg(dep->manifest.name, d.minVersion);
                c.explanation = T("Your library has version %1, which is older than required.").arg(dep->manifest.version);
                mc.issues << c;
                continue;
            }
            if (!enabledIndex.contains(d.id)) {
                c.title = T("%1 is not enabled").arg(dep->manifest.name);
                c.explanation = T("The required mod is installed but not enabled in this profile.");
                mc.issues << c;
            }
        }

        // 5. Game version
        if (m.gameVersion.isEmpty()) {
            CompatIssue c;
            c.status = CompatStatus::Unknown;
            c.title = T("No target game version");
            c.explanation = T("The author did not state which Dota 2 version this mod was made for, so it cannot be "
                              "checked against the current game.");
            mc.issues << c;
        } else if (m_gameVersion.isEmpty()) {
            CompatIssue c;
            c.status = CompatStatus::Unknown;
            c.title = T("Game version unknown");
            c.explanation = T("Dota 2 was not detected, so the mod's target version (%1) cannot be compared.").arg(m.gameVersion);
            mc.issues << c;
        } else if (compareGameVersions(m.gameVersion, m_gameVersion) < 0) {
            CompatIssue c;
            c.status = CompatStatus::Outdated;
            c.title = T("Made for an older game version");
            c.explanation = T("Built for game version %1; the installed game is %2. Updates often rename or move "
                              "models and particles, so the mod may show missing or broken visuals.")
                                .arg(m.gameVersion, m_gameVersion);
            mc.issues << c;
        }

        // 6. Does it replace anything that exists in the current game?
        if (!m_gamePaths.isEmpty() && !filesOf[i].isEmpty()) {
            CompatIssue c;
            c.status = CompatStatus::Outdated;
            int missing = 0;
            for (const ModFile& f : filesOf[i]) {
                if (!m_gamePaths.contains(f.path)) {
                    ++missing;
                    addPath(c, f.path);
                }
            }
            if (missing == filesOf[i].size()) {
                c.title = T("Replaces nothing in the current game");
                c.explanation = T("None of the mod's files exist in the installed game's archive. It probably targets "
                                  "an old file layout and will have no visible effect.");
                mc.issues << c;
            } else if (missing > 0) {
                c.status = CompatStatus::Compatible;
                c.advisory = true;
                c.title = T("%1 new files").arg(missing);
                c.explanation = T("These files do not replace existing game resources. That is normal for new "
                                  "materials or textures referenced by the mod's models.");
                mc.issues << c;
            }
        }

        for (const CompatIssue& c : mc.issues)
            if (!c.advisory && int(c.status) > int(mc.status)) mc.status = c.status;
        std::stable_sort(mc.issues.begin(), mc.issues.end(), [](const CompatIssue& a, const CompatIssue& b) {
            return int(a.status) > int(b.status);
        });
        report.mods << mc;
    }
    return report;
}

CompatIssue CompatibilityEngine::verifyIntegrity(const ModRecord& rec, bool* ok) const
{
    CompatIssue c;
    c.status = CompatStatus::Unsafe;
    int bad = 0;
    for (const ModFile& f : m_lib.files(rec.id(), rec.manifest.version)) {
        QString err;
        const QByteArray d = m_lib.readFile(rec, f.path, &err);
        if (!err.isEmpty() || Crc32::of(d) != f.crc) {
            ++bad;
            addPath(c, f.path);
        }
    }
    *ok = bad == 0;
    if (bad) {
        c.title = T("%1 files changed since import").arg(bad);
        c.explanation = T("The files on disk no longer match the checksums recorded when the mod was imported. "
                          "Re-import the mod from a trusted source.");
    }
    return c;
}

int CompatReport::countWith(CompatStatus s) const
{
    return int(std::count_if(mods.begin(), mods.end(), [s](const ModCompat& m) { return m.status == s; }));
}

CompatStatus CompatReport::worst() const
{
    CompatStatus w = CompatStatus::Compatible;
    for (const auto& m : mods)
        if (int(m.status) > int(w)) w = m.status;
    return w;
}

QString CompatReport::toText() const
{
    QString out = T("Compatibility report") + QStringLiteral(" — ") +
                  QDateTime::currentDateTime().toString(Qt::ISODate) + QLatin1Char('\n');
    out += T("Game version: %1").arg(gameVersion.isEmpty() ? T("not detected") : gameVersion) + QLatin1Char('\n');
    out += T("\"Compatible\" means no problem was detected by these checks. It is not a guarantee that Valve "
             "permits the mod.") + QStringLiteral("\n\n");
    for (const auto& m : mods) {
        out += QStringLiteral("■ %1 (%2): %3\n").arg(m.modName, m.modId, CompatibilityEngine::statusLabel(m.status));
        for (const auto& i : m.issues) {
            out += QStringLiteral("   - [%1] %2\n     %3\n")
                       .arg(i.advisory ? T("note") : CompatibilityEngine::statusLabel(i.status), i.title, i.explanation);
            for (const auto& p : i.paths) out += QStringLiteral("       · ") + p + QLatin1Char('\n');
        }
        out += QLatin1Char('\n');
    }
    return out;
}

QString CompatReport::toHtml() const
{
    QString h = QStringLiteral("<!doctype html><meta charset=utf-8><title>%1</title>"
                               "<style>body{font-family:Segoe UI,sans-serif;background:#0f1117;color:#e6e8ef;"
                               "max-width:900px;margin:24px auto;padding:0 16px}h2{margin-bottom:4px}"
                               ".b{display:inline-block;padding:2px 8px;border-radius:9px;font-size:12px;color:#0f1117}"
                               "li{margin:6px 0}code{color:#9aa3b8}</style>")
                    .arg(esc(T("Compatibility report")));
    h += QStringLiteral("<h1>%1</h1><p>%2</p><p><i>%3</i></p>")
             .arg(esc(T("Compatibility report")),
                  esc(T("Game version: %1").arg(gameVersion.isEmpty() ? T("not detected") : gameVersion)),
                  esc(T("\"Compatible\" means no problem was detected by these checks. It is not a guarantee that "
                        "Valve permits the mod.")));
    for (const auto& m : mods) {
        h += QStringLiteral("<h2>%1 <span class=b style='background:%2'>%3</span></h2><code>%4</code><ul>")
                 .arg(esc(m.modName), CompatibilityEngine::statusColor(m.status),
                      esc(CompatibilityEngine::statusLabel(m.status)), esc(m.modId));
        for (const auto& i : m.issues) {
            h += QStringLiteral("<li><b>%1</b> — %2").arg(esc(i.title), esc(i.explanation));
            if (!i.paths.isEmpty()) h += QStringLiteral("<br><code>") + esc(i.paths.join(QStringLiteral(", "))) + QStringLiteral("</code>");
            h += QStringLiteral("</li>");
        }
        h += QStringLiteral("</ul>");
    }
    return h;
}

QByteArray CompatReport::toJson() const
{
    QJsonArray arr;
    for (const auto& m : mods) {
        QJsonArray issues;
        for (const auto& i : m.issues) {
            QJsonObject o;
            o[QLatin1String("status")] = CompatibilityEngine::statusId(i.status);
            o[QLatin1String("advisory")] = i.advisory;
            o[QLatin1String("title")] = i.title;
            o[QLatin1String("explanation")] = i.explanation;
            o[QLatin1String("relatedMod")] = i.relatedMod;
            o[QLatin1String("paths")] = QJsonArray::fromStringList(i.paths);
            issues.append(o);
        }
        QJsonObject o;
        o[QLatin1String("id")] = m.modId;
        o[QLatin1String("name")] = m.modName;
        o[QLatin1String("status")] = CompatibilityEngine::statusId(m.status);
        o[QLatin1String("issues")] = issues;
        arr.append(o);
    }
    QJsonObject root;
    root[QLatin1String("gameVersion")] = gameVersion;
    root[QLatin1String("generated")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root[QLatin1String("mods")] = arr;
    return QJsonDocument(root).toJson();
}

} // namespace d2cm
