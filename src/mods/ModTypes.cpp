#include "ModTypes.h"
#include "core/I18n.h"

namespace d2cm {

const QList<ModCategory>& ModTypes::categories()
{
    static const QList<ModCategory> list = {
        {QStringLiteral("hero_skin"), ModGroup::Heroes, "Hero skin"},
        {QStringLiteral("arcana"), ModGroup::Heroes, "Arcana"},
        {QStringLiteral("immortal"), ModGroup::Heroes, "Immortal item"},
        {QStringLiteral("persona"), ModGroup::Heroes, "Persona"},
        {QStringLiteral("weapon"), ModGroup::Heroes, "Weapon appearance"},
        {QStringLiteral("custom_appearance"), ModGroup::Heroes, "Custom appearance"},
        {QStringLiteral("hero_effect"), ModGroup::Heroes, "Hero effect"},
        {QStringLiteral("ability_effect"), ModGroup::Heroes, "Ability effect"},
        {QStringLiteral("combination"), ModGroup::Heroes, "Cosmetic combination"},
        {QStringLiteral("weather"), ModGroup::Environment, "Weather"},
        {QStringLiteral("terrain"), ModGroup::Environment, "Terrain"},
        {QStringLiteral("map"), ModGroup::Environment, "Map appearance"},
        {QStringLiteral("lighting"), ModGroup::Environment, "Lighting"},
        {QStringLiteral("ambient"), ModGroup::Environment, "Ambient effects"},
        {QStringLiteral("daynight"), ModGroup::Environment, "Day / night"},
        {QStringLiteral("courier"), ModGroup::Other, "Courier"},
        {QStringLiteral("ward"), ModGroup::Other, "Ward"},
        {QStringLiteral("announcer"), ModGroup::Other, "Announcer"},
        {QStringLiteral("music"), ModGroup::Other, "Music pack"},
        {QStringLiteral("creep"), ModGroup::Other, "Creeps"},
        {QStringLiteral("tower"), ModGroup::Other, "Towers"},
        {QStringLiteral("roshan"), ModGroup::Other, "Roshan"},
        {QStringLiteral("hud"), ModGroup::Other, "HUD / interface"},
        {QStringLiteral("other"), ModGroup::Other, "Other"},
    };
    return list;
}

const ModCategory* ModTypes::category(const QString& id)
{
    for (const auto& c : categories())
        if (c.id == id) return &c;
    return nullptr;
}

QString ModTypes::label(const QString& id)
{
    const ModCategory* c = category(id);
    return c ? T(c->label) : T("Other");
}

ModGroup ModTypes::groupOf(const QString& id)
{
    const ModCategory* c = category(id);
    return c ? c->group : ModGroup::Other;
}

QStringList ModTypes::idsInGroup(ModGroup g)
{
    QStringList out;
    for (const auto& c : categories())
        if (c.group == g) out << c.id;
    return out;
}

bool ModTypes::isValidCategory(const QString& id) { return category(id) != nullptr; }

QString ModTypes::groupLabel(ModGroup g)
{
    switch (g) {
    case ModGroup::Heroes: return T("Heroes");
    case ModGroup::Environment: return T("Environment");
    case ModGroup::Other: return T("Other cosmetics");
    }
    return {};
}

} // namespace d2cm
