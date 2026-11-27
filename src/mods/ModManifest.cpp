#include "ModManifest.h"
#include "ModTypes.h"
#include "core/SemVer.h"

#include <QJsonArray>
#include <algorithm>
#include <QRegularExpression>
#include <QUrl>

namespace d2cm {

namespace {
QStringList toStringList(const QJsonValue& v)
{
    QStringList out;
    for (const QJsonValue& x : v.toArray())
        if (x.isString()) out << x.toString();
    return out;
}
QJsonArray fromStringList(const QStringList& l)
{
    QJsonArray a;
    for (const QString& s : l) a.append(s);
    return a;
}
bool isSafeRelative(const QString& p)
{
    if (p.isEmpty()) return true;
    if (p.startsWith(QLatin1Char('/')) || p.startsWith(QLatin1Char('\\')) || p.contains(QLatin1Char(':')))
        return false;
    for (const QString& part : QString(p).replace(QLatin1Char('\\'), QLatin1Char('/')).split(QLatin1Char('/')))
        if (part == QLatin1String("..")) return false;
    return true;
}
} // namespace

ModManifest ModManifest::fromJson(const QJsonObject& o)
{
    ModManifest m;
    m.id = o.value(QLatin1String("id")).toString().trimmed();
    m.name = o.value(QLatin1String("name")).toString().trimmed();
    m.version = o.value(QLatin1String("version")).toString(m.version).trimmed();
    m.category = o.value(QLatin1String("category")).toString(m.category).trimmed();
    m.hero = o.value(QLatin1String("hero")).toString().trimmed().toLower();
    m.description = o.value(QLatin1String("description")).toString();
    m.author = o.value(QLatin1String("author")).toString();
    m.gameVersion = o.value(QLatin1String("gameVersion")).toVariant().toString();
    m.content = o.value(QLatin1String("content")).toString(m.content);
    m.vpk = o.value(QLatin1String("vpk")).toString();
    m.updateUrl = o.value(QLatin1String("updateUrl")).toString();
    m.changelog = o.value(QLatin1String("changelog")).toString();
    m.tags = toStringList(o.value(QLatin1String("tags")));
    m.conflicts = toStringList(o.value(QLatin1String("conflicts")));
    for (const QJsonValue& d : o.value(QLatin1String("dependencies")).toArray()) {
        if (d.isString()) m.dependencies.push_back({d.toString(), {}});
        else if (d.isObject())
            m.dependencies.push_back({d.toObject().value(QLatin1String("id")).toString(),
                                      d.toObject().value(QLatin1String("minVersion")).toString()});
    }
    const QJsonObject p = o.value(QLatin1String("previews")).toObject();
    m.previewImages = toStringList(p.value(QLatin1String("images")));
    m.previewBefore = p.value(QLatin1String("before")).toString();
    m.previewAfter = p.value(QLatin1String("after")).toString();
    return m;
}

QJsonObject ModManifest::toJson() const
{
    QJsonObject o;
    o[QLatin1String("id")] = id;
    o[QLatin1String("name")] = name;
    o[QLatin1String("version")] = version;
    o[QLatin1String("category")] = category;
    if (!hero.isEmpty()) o[QLatin1String("hero")] = hero;
    o[QLatin1String("description")] = description;
    o[QLatin1String("author")] = author;
    if (!gameVersion.isEmpty()) o[QLatin1String("gameVersion")] = gameVersion;
    if (vpk.isEmpty()) o[QLatin1String("content")] = content;
    else o[QLatin1String("vpk")] = vpk;
    if (!updateUrl.isEmpty()) o[QLatin1String("updateUrl")] = updateUrl;
    if (!changelog.isEmpty()) o[QLatin1String("changelog")] = changelog;
    o[QLatin1String("tags")] = fromStringList(tags);
    o[QLatin1String("conflicts")] = fromStringList(conflicts);
    QJsonArray deps;
    for (const auto& d : dependencies) {
        QJsonObject x;
        x[QLatin1String("id")] = d.id;
        if (!d.minVersion.isEmpty()) x[QLatin1String("minVersion")] = d.minVersion;
        deps.append(x);
    }
    o[QLatin1String("dependencies")] = deps;
    QJsonObject p;
    p[QLatin1String("images")] = fromStringList(previewImages);
    if (!previewBefore.isEmpty()) p[QLatin1String("before")] = previewBefore;
    if (!previewAfter.isEmpty()) p[QLatin1String("after")] = previewAfter;
    o[QLatin1String("previews")] = p;
    return o;
}

QStringList ModManifest::validate() const
{
    QStringList e;
    static const QRegularExpression idRe(QStringLiteral("^[a-z0-9][a-z0-9._-]{1,63}$"));
    if (!idRe.match(id).hasMatch())
        e << QStringLiteral("id must be 2-64 chars: lowercase letters, digits, '.', '_' or '-'");
    if (name.isEmpty()) e << QStringLiteral("name is required");
    if (!SemVer::parse(version).valid) e << QStringLiteral("version must look like 1.2.3");
    if (!ModTypes::isValidCategory(category)) e << QStringLiteral("unknown category '%1'").arg(category);
    for (const QString& p : QStringList{content, vpk, previewBefore, previewAfter} + previewImages)
        if (!isSafeRelative(p)) e << QStringLiteral("path '%1' must be relative and stay inside the mod folder").arg(p);
    if (!updateUrl.isEmpty() && QUrl(updateUrl).scheme() != QLatin1String("https"))
        e << QStringLiteral("updateUrl must use https");
    for (const auto& d : dependencies)
        if (d.id.isEmpty()) e << QStringLiteral("dependency without id");
    if (conflicts.contains(id) || std::any_of(dependencies.begin(), dependencies.end(),
                                              [this](const ModDependency& d) { return d.id == id; }))
        e << QStringLiteral("a mod cannot depend on or conflict with itself");
    return e;
}

QString ModManifest::makeId(const QString& text)
{
    QString s = text.toLower();
    s.replace(QRegularExpression(QStringLiteral("[^a-z0-9._-]+")), QStringLiteral("-"));
    s.replace(QRegularExpression(QStringLiteral("^[-._]+|[-._]+$")), QString());
    if (s.size() < 2) s = QStringLiteral("mod-") + s;
    return s.left(64);
}

} // namespace d2cm
