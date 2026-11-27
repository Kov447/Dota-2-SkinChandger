#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

namespace d2cm {

struct HeroInfo {
    QString internalName;   ///< npc_dota_hero_antimage
    QString shortName;      ///< antimage
    QString displayName;    ///< Anti-Mage (workshop_guide_name) or prettified short name
    QString primaryAttribute;
    QStringList roles;
};

/// Hero list read from the game's own data (scripts/npc/npc_heroes.txt
/// inside pak01_dir.vpk). Read-only; never shipped with the app.
class HeroCatalog {
public:
    bool loadFromVpk(const QString& pakPath, QString* error = nullptr);
    bool loadFromText(const QString& npcHeroesText, QString* error = nullptr);

    const QVector<HeroInfo>& heroes() const { return m_heroes; }
    const HeroInfo* byShortName(const QString& shortName) const;
    bool isEmpty() const { return m_heroes.isEmpty(); }

    /// "npc_dota_hero_queenofpain" -> "queenofpain"; passes through short names.
    static QString toShortName(const QString& name);
    static QString prettify(const QString& shortName);

private:
    QVector<HeroInfo> m_heroes;
};

} // namespace d2cm
