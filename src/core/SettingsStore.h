#pragma once
#include <QObject>
#include <QVariant>

namespace d2cm {
class Database;

/// Typed key/value settings persisted in the SQLite `settings` table.
class SettingsStore : public QObject {
    Q_OBJECT
public:
    explicit SettingsStore(Database& db, QObject* parent = nullptr);

    QVariant value(const QString& key, const QVariant& fallback = {}) const;
    QString string(const QString& key, const QString& fallback = {}) const;
    bool boolean(const QString& key, bool fallback = false) const;
    void setValue(const QString& key, const QVariant& value);
    void remove(const QString& key);

    // Well-known keys
    static inline const QString kLanguage = QStringLiteral("ui/language");
    static inline const QString kDotaPathOverride = QStringLiteral("game/dotaPathOverride");
    static inline const QString kActiveProfile = QStringLiteral("profiles/active");
    static inline const QString kUpdateManifestUrl = QStringLiteral("update/manifestUrl");
    static inline const QString kCheckUpdatesOnStart = QStringLiteral("update/checkOnStart");
    static inline const QString kLastSeenGameVersion = QStringLiteral("game/lastSeenVersion");
    static inline const QString kPresentMonPath = QStringLiteral("bench/presentMonPath");
    static inline const QString kAnimations = QStringLiteral("ui/animations");

Q_SIGNALS:
    void changed(const QString& key);

private:
    Database& m_db;
};

} // namespace d2cm
