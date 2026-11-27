#pragma once
#include "core/FileUtil.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>
#include <QtEndian>

namespace testutil {

inline void write(const QString& path, const QByteArray& data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    d2cm::FileUtil::writeFileAtomic(path, data);
}

/// Creates a mod folder with mod.json and loose content files.
inline QString makeModFolder(const QString& root, const QJsonObject& manifest, const QMap<QString, QByteArray>& files)
{
    const QString dir = root + QLatin1Char('/') + manifest.value(QLatin1String("id")).toString() + QLatin1Char('-') +
                        manifest.value(QLatin1String("version")).toString(QStringLiteral("1.0.0"));
    write(dir + QStringLiteral("/mod.json"), QJsonDocument(manifest).toJson());
    for (auto it = files.begin(); it != files.end(); ++it) write(dir + QStringLiteral("/content/") + it.key(), it.value());
    return dir;
}

inline QJsonObject manifest(const QString& id, const QString& category = QStringLiteral("weather"),
                            const QString& version = QStringLiteral("1.0.0"))
{
    QJsonObject o;
    o[QLatin1String("id")] = id;
    o[QLatin1String("name")] = id.toUpper();
    o[QLatin1String("version")] = version;
    o[QLatin1String("category")] = category;
    return o;
}

/// Creates a fake Dota 2 install (steam.inf, appmanifest, gameinfo, cfg).
inline QString makeFakeInstall(const QString& root, const QString& clientVersion = QStringLiteral("6620"))
{
    const QString install = root + QStringLiteral("/steamapps/common/dota 2 beta");
    const QString game = install + QStringLiteral("/game/dota");
    write(game + QStringLiteral("/steam.inf"),
          QStringLiteral("ClientVersion=%1\nPatchVersion=7.39\nSourceRevision=1\n").arg(clientVersion).toUtf8());
    write(root + QStringLiteral("/steamapps/appmanifest_570.acf"), "\"AppState\"\n{\n\t\"buildid\"\t\t\"123456\"\n}\n");
    write(game + QStringLiteral("/gameinfo.gi"),
          "\"GameInfo\"\n{\n\tFileSystem\n\t{\n\t\tSearchPaths\n\t\t{\n\t\t\tGame\tdota\n\t\t\tGame\tcore\n\t\t}\n\t}\n}\n");
    write(game + QStringLiteral("/cfg/video.txt"),
          "\"config\"\n{\n\t\"setting.defaultres\"\t\t\"1920\"\n\t\"setting.defaultresheight\"\t\t\"1080\"\n"
          "\t\"setting.mat_vsync\"\t\t\"1\"\n}\n");
    return install;
}

} // namespace testutil
