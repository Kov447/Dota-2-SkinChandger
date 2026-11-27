#include "AppContext.h"
#include "compat/CompatibilityEngine.h"
#include "core/AppPaths.h"
#include "vpk/VpkArchive.h"

#include <QFutureWatcher>
#include <QSet>
#include <QtConcurrent>

namespace d2cm {

namespace {
struct InstallResult {
    DotaInstall install;
    HeroCatalog heroes;
};
} // namespace

AppContext::AppContext(QObject* parent) : QObject(parent) {}
AppContext::~AppContext() { if (m_monitor) m_monitor->stop(); }

bool AppContext::initialize(QString* error)
{
    if (!AppPaths::ensureAll()) {
        if (error) *error = QStringLiteral("Cannot create the data directory %1").arg(AppPaths::root());
        return false;
    }
    m_db = std::make_unique<Database>();
    if (!m_db->open(AppPaths::database(), error)) return false;
    m_settings = std::make_unique<SettingsStore>(*m_db);
    m_library = std::make_unique<ModLibrary>(*m_db, AppPaths::library());
    m_profiles = std::make_unique<ProfileManager>(*m_db, *m_settings);
    m_backups = std::make_unique<BackupManager>(*m_db, AppPaths::backups());
    m_backups->setProfileManager(m_profiles.get());
    m_benchmark = std::make_unique<Benchmark>(*m_db);
    m_updates = std::make_unique<UpdateManager>(*m_db, AppPaths::updates());
    m_updates->setManifestUrl(QUrl(m_settings->string(SettingsStore::kUpdateManifestUrl)));
    m_monitor = std::make_unique<SystemMonitor>();
    m_profiles->ensureDefault();

    connect(m_library.get(), &ModLibrary::changed, this, &AppContext::modsChanged);
    connect(m_profiles.get(), &ProfileManager::changed, this, &AppContext::profileChanged);
    connect(m_profiles.get(), &ProfileManager::activeChanged, this, &AppContext::profileChanged);
    connect(m_settings.get(), &SettingsStore::changed, this, [this](const QString& key) {
        if (key == SettingsStore::kUpdateManifestUrl)
            m_updates->setManifestUrl(QUrl(m_settings->string(SettingsStore::kUpdateManifestUrl)));
        if (key == SettingsStore::kDotaPathOverride) refreshInstall();
    });
    return true;
}

void AppContext::refreshInstall()
{
    const QString overrideDir = m_settings->string(SettingsStore::kDotaPathOverride);
    auto* w = new QFutureWatcher<InstallResult>(this);
    connect(w, &QFutureWatcher<InstallResult>::finished, this, [this, w] {
        InstallResult r = w->result();
        w->deleteLater();
        const bool pakChanged = r.install.pakPath != m_install.pakPath;
        m_install = r.install;
        m_heroes = r.heroes;
        if (pakChanged) {
            m_gamePaths.clear();
            m_gamePathsLoaded = false;
        }
        if (m_install.found) m_updates->noteGameVersion(m_install.versionKey());
        Q_EMIT installChanged();
        Q_EMIT heroesChanged();
    });
    w->setFuture(QtConcurrent::run([overrideDir] {
        InstallResult r;
        r.install = DotaLocator::locate(overrideDir);
        if (r.install.found) {
            QString err;
            if (!r.heroes.loadFromVpk(r.install.pakPath, &err)) qWarning() << "Hero list:" << err;
        }
        return r;
    }));
}

void AppContext::loadHardware()
{
    auto* w = new QFutureWatcher<HardwareInfo>(this);
    connect(w, &QFutureWatcher<HardwareInfo>::finished, this, [this, w] {
        m_hardware = w->result();
        m_hardware.detectScreen();
        m_hardwareReady = true;
        w->deleteLater();
        Q_EMIT hardwareChanged();
    });
    w->setFuture(QtConcurrent::run([] { return HardwareInfo::detect(false); }));
}

void AppContext::loadGamePaths()
{
    if (m_loadingPaths || m_gamePathsLoaded || !m_install.found) return;
    m_loadingPaths = true;
    const QString pak = m_install.pakPath;
    auto* w = new QFutureWatcher<QSet<QString>>(this);
    connect(w, &QFutureWatcher<QSet<QString>>::finished, this, [this, w] {
        m_gamePaths = w->result();
        m_gamePathsLoaded = !m_gamePaths.isEmpty();
        m_loadingPaths = false;
        w->deleteLater();
        Q_EMIT gamePathsChanged();
    });
    w->setFuture(QtConcurrent::run([pak] {
        QSet<QString> s;
        VpkArchive v;
        if (v.open(pak)) {
            s.reserve(int(v.entries().size()));
            for (const auto& e : v.entries()) s.insert(e.path);
        }
        return s;
    }));
}

QVector<ModRecord> AppContext::enabledMods() const
{
    QVector<ModRecord> out;
    const auto p = m_profiles->active();
    if (!p) return out;
    for (const QString& id : p->modIds)
        if (auto r = m_library->get(id)) out << *r;
    return out;
}

bool AppContext::isEnabled(const QString& modId) const { return m_profiles->isModEnabled(activeProfileId(), modId); }

void AppContext::setEnabled(const QString& modId, bool on) { m_profiles->setModEnabled(activeProfileId(), modId, on); }

CompatReport AppContext::analyzeActiveProfile() const
{
    CompatibilityEngine e(*m_library);
    e.setGameVersion(m_install.found ? m_install.versionKey() : QString());
    if (m_gamePathsLoaded) e.setGamePaths(m_gamePaths);
    return e.analyze(enabledMods());
}

QStringList AppContext::knownHeroShortNames() const
{
    QStringList out;
    for (const auto& h : m_heroes.heroes()) out << h.shortName;
    for (const auto& m : m_library->list())
        if (!m.manifest.hero.isEmpty() && !out.contains(m.manifest.hero)) out << m.manifest.hero;
    return out;
}

} // namespace d2cm
