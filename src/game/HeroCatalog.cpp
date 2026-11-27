#include "HeroCatalog.h"
#include "core/KeyValues.h"
#include "vpk/VpkArchive.h"

#include <algorithm>

namespace d2cm {

namespace {
const QString kPrefix = QStringLiteral("npc_dota_hero_");
}

QString HeroCatalog::toShortName(const QString& name)
{
    const QString n = name.trimmed().toLower();
    return n.startsWith(kPrefix) ? n.mid(kPrefix.size()) : n;
}

QString HeroCatalog::prettify(const QString& shortName)
{
    QStringList parts = shortName.split(QLatin1Char('_'), Qt::SkipEmptyParts);
    for (QString& p : parts) p[0] = p[0].toUpper();
    return parts.join(QLatin1Char(' '));
}

bool HeroCatalog::loadFromVpk(const QString& pakPath, QString* error)
{
    VpkArchive vpk;
    if (!vpk.open(pakPath, error)) return false;
    const VpkEntry* e = vpk.find(QStringLiteral("scripts/npc/npc_heroes.txt"));
    if (!e) {
        if (error) *error = QStringLiteral("scripts/npc/npc_heroes.txt not found in %1").arg(pakPath);
        return false;
    }
    const QByteArray data = vpk.read(*e, error);
    if (data.isEmpty()) return false;
    return loadFromText(QString::fromUtf8(data), error);
}

bool HeroCatalog::loadFromText(const QString& text, QString* error)
{
    const auto root = KeyValues::parse(text, error);
    if (!root) return false;
    const KeyValues* heroes = root->child(QStringLiteral("DOTAHeroes"));
    if (!heroes) {
        if (error) *error = QStringLiteral("DOTAHeroes section missing");
        return false;
    }
    m_heroes.clear();
    for (const auto& c : heroes->children) {
        if (!c->isSection) continue;
        const QString key = c->key.toLower();
        if (!key.startsWith(kPrefix) || key == QLatin1String("npc_dota_hero_base")) continue;
        HeroInfo h;
        h.internalName = key;
        h.shortName = toShortName(key);
        h.displayName = c->get(QStringLiteral("workshop_guide_name"));
        if (h.displayName.isEmpty()) h.displayName = prettify(h.shortName);
        const QString attr = c->get(QStringLiteral("AttributePrimary"));
        if (attr.contains(QLatin1String("STRENGTH"))) h.primaryAttribute = QStringLiteral("Strength");
        else if (attr.contains(QLatin1String("AGILITY"))) h.primaryAttribute = QStringLiteral("Agility");
        else if (attr.contains(QLatin1String("INTELLECT"))) h.primaryAttribute = QStringLiteral("Intelligence");
        else if (attr.contains(QLatin1String("ALL"))) h.primaryAttribute = QStringLiteral("Universal");
        h.roles = c->get(QStringLiteral("Role")).split(QLatin1Char(','), Qt::SkipEmptyParts);
        m_heroes.push_back(h);
    }
    std::sort(m_heroes.begin(), m_heroes.end(), [](const HeroInfo& a, const HeroInfo& b) {
        return a.displayName.localeAwareCompare(b.displayName) < 0;
    });
    return !m_heroes.isEmpty();
}

const HeroInfo* HeroCatalog::byShortName(const QString& shortName) const
{
    const QString s = toShortName(shortName);
    for (const auto& h : m_heroes)
        if (h.shortName == s) return &h;
    return nullptr;
}

} // namespace d2cm
