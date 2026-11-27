#include "SettingsStore.h"
#include "Database.h"

#include <QSqlQuery>

namespace d2cm {

SettingsStore::SettingsStore(Database& db, QObject* parent) : QObject(parent), m_db(db) {}

QVariant SettingsStore::value(const QString& key, const QVariant& fallback) const
{
    QSqlQuery q(m_db.db());
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next()) return q.value(0);
    return fallback;
}

QString SettingsStore::string(const QString& key, const QString& fallback) const
{
    return value(key, fallback).toString();
}

bool SettingsStore::boolean(const QString& key, bool fallback) const
{
    const QVariant v = value(key);
    if (!v.isValid() || v.isNull()) return fallback;
    const QString s = v.toString().toLower();
    return s == QLatin1String("1") || s == QLatin1String("true");
}

void SettingsStore::setValue(const QString& key, const QVariant& value)
{
    QVariant stored = value;
    if (value.typeId() == QMetaType::Bool) stored = value.toBool() ? QStringLiteral("1") : QStringLiteral("0");
    m_db.exec(QStringLiteral("INSERT INTO settings(key, value) VALUES(?, ?) "
                             "ON CONFLICT(key) DO UPDATE SET value = excluded.value"),
              {key, stored.toString()});
    Q_EMIT changed(key);
}

void SettingsStore::remove(const QString& key)
{
    m_db.exec(QStringLiteral("DELETE FROM settings WHERE key = ?"), {key});
    Q_EMIT changed(key);
}

} // namespace d2cm
