#pragma once
#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVector>
#include <functional>
#include <optional>

namespace d2cm {
class Database;
class SettingsStore;

struct Profile {
    int id = 0;
    QString name;
    QJsonObject data;        ///< optimisation profile, launch options, notes
    QDateTime created;
    QDateTime updated;
    QStringList modIds;      ///< enabled mods, highest priority first

    QString optimization() const { return data.value(QLatin1String("optimization")).toString(); }
    QString launchOptions() const { return data.value(QLatin1String("launchOptions")).toString(); }
};

/// Unlimited named profiles. Each profile holds its own set of enabled
/// mods (with priority order) and its own optimisation settings.
class ProfileManager : public QObject {
    Q_OBJECT
public:
    ProfileManager(Database& db, SettingsStore& settings, QObject* parent = nullptr);

    /// Creates "Default" when the table is empty. Returns the active id.
    int ensureDefault();

    QVector<Profile> list() const;
    std::optional<Profile> get(int id) const;
    std::optional<Profile> byName(const QString& name) const;

    std::optional<int> create(const QString& name, QString* error = nullptr);
    bool rename(int id, const QString& name, QString* error = nullptr);
    std::optional<int> duplicate(int id, const QString& newName, QString* error = nullptr);
    bool remove(int id, QString* error = nullptr);
    bool setData(int id, const QJsonObject& data);

    int activeId() const;
    std::optional<Profile> active() const;
    bool setActive(int id);

    bool setModEnabled(int profileId, const QString& modId, bool enabled);
    bool isModEnabled(int profileId, const QString& modId) const;
    bool setModOrder(int profileId, const QStringList& orderedIds);

    /// JSON export: { format, name, data, mods:[{id,version}] }.
    QByteArray exportProfile(int id, const std::function<QString(const QString&)>& versionOf = {}) const;
    bool exportProfileToFile(int id, const QString& path, QString* error = nullptr,
                             const std::function<QString(const QString&)>& versionOf = {}) const;
    /// Imports a profile; a unique name is chosen if it already exists.
    /// @p missingMods receives ids that are not in the library (when @p exists is given).
    std::optional<int> importProfile(const QByteArray& json, QString* error = nullptr,
                                     const std::function<bool(const QString&)>& exists = {},
                                     QStringList* missingMods = nullptr);

    QString uniqueName(const QString& base) const;

Q_SIGNALS:
    void changed();
    void activeChanged(int id);

private:
    bool validName(const QString& name, int ignoreId, QString* error) const;
    Database& m_db;
    SettingsStore& m_settings;
};

} // namespace d2cm
