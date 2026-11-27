#include "AppPaths.h"
#include <QDir>
#include <QStandardPaths>

namespace d2cm {

namespace { QString g_override; }

void AppPaths::setRootOverride(const QString& root) { g_override = root; }

QString AppPaths::root()
{
    if (!g_override.isEmpty()) return g_override;
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString AppPaths::database() { return root() + QStringLiteral("/d2cm.sqlite"); }
QString AppPaths::library()  { return root() + QStringLiteral("/library"); }
QString AppPaths::backups()  { return root() + QStringLiteral("/backups"); }
QString AppPaths::logs()     { return root() + QStringLiteral("/logs"); }
QString AppPaths::updates()  { return root() + QStringLiteral("/updates"); }
QString AppPaths::exports()  { return root() + QStringLiteral("/exports"); }

bool AppPaths::ensureAll()
{
    bool ok = true;
    for (const QString& d : {root(), library(), backups(), logs(), updates(), exports()})
        ok = QDir().mkpath(d) && ok;
    return ok;
}

} // namespace d2cm
