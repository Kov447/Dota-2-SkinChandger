#include "DotaLocator.h"
#include "core/FileUtil.h"
#include "core/KeyValues.h"
#include "perf/SystemMonitor.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>

namespace d2cm {

namespace {
const QString kDotaFolder = QStringLiteral("dota 2 beta");

QString readText(const QString& path)
{
    bool ok = false;
    const QByteArray d = FileUtil::readFile(path, &ok);
    return ok ? QString::fromUtf8(d) : QString();
}
} // namespace

QString DotaLocator::steamPath()
{
#ifdef Q_OS_WIN
    for (const char* key : {"HKEY_CURRENT_USER\\Software\\Valve\\Steam",
                            "HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Valve\\Steam",
                            "HKEY_LOCAL_MACHINE\\SOFTWARE\\Valve\\Steam"}) {
        QSettings reg(QString::fromLatin1(key), QSettings::NativeFormat);
        QString p = reg.value(QStringLiteral("SteamPath")).toString();
        if (p.isEmpty()) p = reg.value(QStringLiteral("InstallPath")).toString();
        if (!p.isEmpty() && QDir(p).exists()) return QDir::cleanPath(p);
    }
    for (const char* p : {"C:/Program Files (x86)/Steam", "C:/Program Files/Steam"})
        if (QDir(QString::fromLatin1(p)).exists()) return QString::fromLatin1(p);
    return {};
#else
    const QString home = QDir::homePath();
    for (const QString& p : {home + QStringLiteral("/.steam/steam"),
                             home + QStringLiteral("/.local/share/Steam"),
                             home + QStringLiteral("/Library/Application Support/Steam")})
        if (QDir(p).exists()) return QFileInfo(p).canonicalFilePath();
    return {};
#endif
}

QStringList DotaLocator::steamLibraries(const QString& steam)
{
    QStringList libs;
    if (steam.isEmpty()) return libs;
    libs << QDir::cleanPath(steam);
    const QString vdf = readText(steam + QStringLiteral("/steamapps/libraryfolders.vdf"));
    if (vdf.isEmpty()) return libs;
    const auto root = KeyValues::parse(vdf);
    if (!root) return libs;
    const KeyValues* folders = root->child(QStringLiteral("libraryfolders"));
    if (!folders) folders = root->child(QStringLiteral("LibraryFolders"));
    if (!folders) return libs;
    for (const auto& c : folders->children) {
        QString path = c->isSection ? c->get(QStringLiteral("path")) : c->value;  // new / old format
        if (path.isEmpty() || !QDir(path).exists()) continue;
        path = QDir::cleanPath(path);
        if (!libs.contains(path, Qt::CaseInsensitive)) libs << path;
    }
    return libs;
}

bool DotaLocator::inspect(const QString& installDir, DotaInstall* out)
{
    const QString gameDir = installDir + QStringLiteral("/game/dota");
    const QString inf = gameDir + QStringLiteral("/steam.inf");
    if (!QFile::exists(inf)) return false;

    out->found = true;
    out->installDir = QDir::cleanPath(installDir);
    out->gameDir = QDir::cleanPath(gameDir);
    out->cfgDir = out->gameDir + QStringLiteral("/cfg");
    out->pakPath = out->gameDir + QStringLiteral("/pak01_dir.vpk");

    for (const QString& line : readText(inf).split(QLatin1Char('\n'))) {
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq < 0) continue;
        const QString k = line.left(eq).trimmed();
        const QString v = line.mid(eq + 1).trimmed();
        if (k.compare(QLatin1String("ClientVersion"), Qt::CaseInsensitive) == 0) out->clientVersion = v;
        else if (k.compare(QLatin1String("PatchVersion"), Qt::CaseInsensitive) == 0) out->patchVersion = v;
        else if (k.compare(QLatin1String("SourceRevision"), Qt::CaseInsensitive) == 0) out->sourceRevision = v;
    }

    // appmanifest lives in <library>/steamapps next to "common".
    const QString manifest = QDir::cleanPath(installDir + QStringLiteral("/../../appmanifest_570.acf"));
    if (const auto acf = KeyValues::parse(readText(manifest))) {
        if (const KeyValues* st = acf->child(QStringLiteral("AppState")))
            out->buildId = st->get(QStringLiteral("buildid"));
    }

    // gameinfo.gi search paths (read-only, informational).
    if (const auto gi = KeyValues::parse(readText(gameDir + QStringLiteral("/gameinfo.gi")))) {
        if (const KeyValues* sp = gi->find(QStringLiteral("GameInfo/FileSystem/SearchPaths")))
            for (const auto& c : sp->children)
                if (!c->isSection) out->searchPaths << c->key + QLatin1Char(' ') + c->value;
    }
    return true;
}

DotaInstall DotaLocator::locate(const QString& overrideDir)
{
    DotaInstall r;
    r.steamPath = steamPath();

    if (!overrideDir.isEmpty()) {
        QString d = QDir::cleanPath(overrideDir);
        // Accept install root, game/dota or game folder.
        for (const QString& cand : {d, d + QStringLiteral("/../.."), d + QStringLiteral("/..")}) {
            if (inspect(QDir::cleanPath(cand), &r)) return r;
        }
        r.error = QStringLiteral("The selected folder does not contain a Dota 2 installation (game/dota/steam.inf not found).");
    }

    for (const QString& lib : steamLibraries(r.steamPath)) {
        if (inspect(lib + QStringLiteral("/steamapps/common/") + kDotaFolder, &r)) {
            r.error.clear();
            return r;
        }
    }
    if (r.error.isEmpty())
        r.error = r.steamPath.isEmpty() ? QStringLiteral("Steam installation was not found.")
                                        : QStringLiteral("Dota 2 was not found in any Steam library.");
    return r;
}

bool DotaLocator::isGameRunning()
{
    for (const auto& p : SystemMonitor::processes()) {
        const QString n = p.name.toLower();
        if (n == QLatin1String("dota2.exe") || n == QLatin1String("dota2")) return true;
    }
    return false;
}

} // namespace d2cm
