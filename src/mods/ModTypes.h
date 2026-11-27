#pragma once
#include <QString>
#include <QStringList>

namespace d2cm {

/// Top-level grouping shown in navigation.
enum class ModGroup { Heroes, Environment, Other };

/// Category ids are stable strings stored in mod.json and the database.
struct ModCategory {
    QString id;
    ModGroup group;
    const char* label;   ///< English label (translated through T())
};

class ModTypes {
public:
    static const QList<ModCategory>& categories();
    static const ModCategory* category(const QString& id);
    static QString label(const QString& categoryId);       ///< translated
    static ModGroup groupOf(const QString& categoryId);
    static QStringList idsInGroup(ModGroup g);
    static bool isValidCategory(const QString& id);
    static QString groupLabel(ModGroup g);                  ///< translated
};

} // namespace d2cm
