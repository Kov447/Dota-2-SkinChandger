#include "Optimizer.h"
#include "backup/BackupManager.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "game/DotaLocator.h"

#include <QFile>
#include <QRegularExpression>

namespace d2cm {

namespace {
const QString kBegin = QStringLiteral("// >>> D2 Cosmetic Manager");
const QString kEnd = QStringLiteral("// <<< D2 Cosmetic Manager");
constexpr auto A = SettingTarget::Autoexec;
constexpr auto V = SettingTarget::Video;
constexpr auto L = SettingTarget::LaunchOption;

// Explanations (English source strings; translated at display time).
const char* const kFpsUncapped = "Removes the frame-rate cap. More FPS only helps if the GPU/CPU can deliver it.";
const char* const kShadowsOff = "Disables dynamic shadows from the global light: one of the most expensive effects.";
const char* const kShadowsLow = "Low-quality dynamic shadows: keeps depth cues at a moderate cost.";
const char* const kShadowsHigh = "Highest shadow quality.";
const char* const kFogOff = "Disables deferred height fog (atmospheric haze).";
const char* const kFogOn = "Keeps atmospheric height fog.";
const char* const kAaOff = "Disables screen-space anti-aliasing: sharper but jaggier edges, slightly faster.";
const char* const kAaOn = "Screen-space anti-aliasing for smoother edges.";
const char* const kSpecOff = "Disables specular highlights on surfaces.";
const char* const kSpecOn = "Keeps specular highlights on surfaces.";
const char* const kBloomOff = "Disables bloom on specular highlights.";
const char* const kBloomOn = "Keeps bloom on specular highlights.";
const char* const kWaterCheap = "Uses the cheap water shader on the river.";
const char* const kWaterFull = "Uses the full-quality water shader.";
const char* const kSsaoOff = "Disables ambient occlusion (contact shadows).";
const char* const kSsaoOn = "Enables ambient occlusion for more depth.";
const char* const kEmbers = "Turns off the animated embers in the main menu (menu only).";
const char* const kPortrait = "Stops the animated hero portrait in the HUD.";
const char* const kVsyncOff = "Turns V-Sync off: lower input latency, possible tearing.";
const char* const kVsyncOn = "Turns V-Sync on: no tearing, adds some input latency.";
const char* const kFullscreen = "Exclusive fullscreen usually gives the lowest latency and best frame pacing.";
const char* const kNovid = "Skips the intro video at launch (startup time only).";
const char* const kHigh = "Asks Windows to run Dota 2 at high process priority.";
const char* const kMap = "Preloads the map at startup so the first match loads faster.";
const char* const kDx11 = "Forces the DirectX 11 renderer, often the most stable choice on older GPUs.";
const char* const kFpsCap60 = "Caps FPS at 60 to keep weak systems cooler and frame times stable.";
const char* const kFpsCap240 = "Caps FPS at 240: avoids wasted power while staying above common refresh rates.";

QString esc(const QString& s) { return QRegularExpression::escape(s); }
} // namespace

const QVector<OptimizerProfile>& Optimizer::profiles()
{
    static const QVector<OptimizerProfile> list = {
        {QStringLiteral("max_fps"), "Maximum FPS",
         "Turns off the most expensive effects (shadows, fog, AO, specular) for the highest frame rate.",
         {{A, QStringLiteral("fps_max"), QStringLiteral("0"), kFpsUncapped},
          {A, QStringLiteral("cl_globallight_shadow_mode"), QStringLiteral("0"), kShadowsOff},
          {A, QStringLiteral("r_deferred_height_fog"), QStringLiteral("0"), kFogOff},
          {A, QStringLiteral("r_screenspace_aa"), QStringLiteral("0"), kAaOff},
          {A, QStringLiteral("r_deferred_specular"), QStringLiteral("0"), kSpecOff},
          {A, QStringLiteral("r_deferred_specular_bloom"), QStringLiteral("0"), kBloomOff},
          {A, QStringLiteral("dota_cheap_water"), QStringLiteral("1"), kWaterCheap},
          {A, QStringLiteral("r_ssao"), QStringLiteral("0"), kSsaoOff},
          {A, QStringLiteral("dota_embers"), QStringLiteral("0"), kEmbers},
          {A, QStringLiteral("dota_portrait_animate"), QStringLiteral("0"), kPortrait},
          {V, QStringLiteral("setting.mat_vsync"), QStringLiteral("0"), kVsyncOff},
          {V, QStringLiteral("setting.fullscreen"), QStringLiteral("1"), kFullscreen},
          {L, QStringLiteral("-novid"), {}, kNovid},
          {L, QStringLiteral("-high"), {}, kHigh},
          {L, QStringLiteral("-map"), QStringLiteral("dota"), kMap}}},
        {QStringLiteral("balanced"), "Balanced",
         "Keeps the visuals that matter (low shadows, fog, anti-aliasing) and drops only costly extras.",
         {{A, QStringLiteral("fps_max"), QStringLiteral("240"), kFpsCap240},
          {A, QStringLiteral("cl_globallight_shadow_mode"), QStringLiteral("1"), kShadowsLow},
          {A, QStringLiteral("r_deferred_height_fog"), QStringLiteral("1"), kFogOn},
          {A, QStringLiteral("r_screenspace_aa"), QStringLiteral("1"), kAaOn},
          {A, QStringLiteral("r_deferred_specular"), QStringLiteral("1"), kSpecOn},
          {A, QStringLiteral("r_deferred_specular_bloom"), QStringLiteral("0"), kBloomOff},
          {A, QStringLiteral("dota_cheap_water"), QStringLiteral("0"), kWaterFull},
          {A, QStringLiteral("r_ssao"), QStringLiteral("0"), kSsaoOff},
          {A, QStringLiteral("dota_embers"), QStringLiteral("0"), kEmbers},
          {V, QStringLiteral("setting.mat_vsync"), QStringLiteral("0"), kVsyncOff},
          {L, QStringLiteral("-novid"), {}, kNovid},
          {L, QStringLiteral("-map"), QStringLiteral("dota"), kMap}}},
        {QStringLiteral("max_quality"), "Maximum Quality",
         "Enables every quality effect and V-Sync for the best-looking, tear-free picture.",
         {{A, QStringLiteral("fps_max"), QStringLiteral("0"), kFpsUncapped},
          {A, QStringLiteral("cl_globallight_shadow_mode"), QStringLiteral("3"), kShadowsHigh},
          {A, QStringLiteral("r_deferred_height_fog"), QStringLiteral("1"), kFogOn},
          {A, QStringLiteral("r_screenspace_aa"), QStringLiteral("1"), kAaOn},
          {A, QStringLiteral("r_deferred_specular"), QStringLiteral("1"), kSpecOn},
          {A, QStringLiteral("r_deferred_specular_bloom"), QStringLiteral("1"), kBloomOn},
          {A, QStringLiteral("dota_cheap_water"), QStringLiteral("0"), kWaterFull},
          {A, QStringLiteral("r_ssao"), QStringLiteral("1"), kSsaoOn},
          {V, QStringLiteral("setting.mat_vsync"), QStringLiteral("1"), kVsyncOn},
          {L, QStringLiteral("-novid"), {}, kNovid}}},
        {QStringLiteral("low_end"), "Low-End PC",
         "Everything from Maximum FPS plus a 60 FPS cap and the DX11 renderer for weak or older hardware.",
         {{A, QStringLiteral("fps_max"), QStringLiteral("60"), kFpsCap60},
          {A, QStringLiteral("cl_globallight_shadow_mode"), QStringLiteral("0"), kShadowsOff},
          {A, QStringLiteral("r_deferred_height_fog"), QStringLiteral("0"), kFogOff},
          {A, QStringLiteral("r_screenspace_aa"), QStringLiteral("0"), kAaOff},
          {A, QStringLiteral("r_deferred_specular"), QStringLiteral("0"), kSpecOff},
          {A, QStringLiteral("r_deferred_specular_bloom"), QStringLiteral("0"), kBloomOff},
          {A, QStringLiteral("dota_cheap_water"), QStringLiteral("1"), kWaterCheap},
          {A, QStringLiteral("r_ssao"), QStringLiteral("0"), kSsaoOff},
          {A, QStringLiteral("dota_embers"), QStringLiteral("0"), kEmbers},
          {A, QStringLiteral("dota_portrait_animate"), QStringLiteral("0"), kPortrait},
          {V, QStringLiteral("setting.mat_vsync"), QStringLiteral("0"), kVsyncOff},
          {V, QStringLiteral("setting.fullscreen"), QStringLiteral("1"), kFullscreen},
          {L, QStringLiteral("-novid"), {}, kNovid},
          {L, QStringLiteral("-dx11"), {}, kDx11},
          {L, QStringLiteral("-map"), QStringLiteral("dota"), kMap}}},
        {QStringLiteral("competitive"), "Competitive Settings",
         "Lowest latency: uncapped FPS, no V-Sync, exclusive fullscreen. Ability and hero visuals are not reduced.",
         {{A, QStringLiteral("fps_max"), QStringLiteral("0"), kFpsUncapped},
          {A, QStringLiteral("cl_globallight_shadow_mode"), QStringLiteral("1"), kShadowsLow},
          {A, QStringLiteral("r_deferred_height_fog"), QStringLiteral("0"), kFogOff},
          {A, QStringLiteral("r_screenspace_aa"), QStringLiteral("0"), kAaOff},
          {A, QStringLiteral("r_ssao"), QStringLiteral("0"), kSsaoOff},
          {A, QStringLiteral("dota_embers"), QStringLiteral("0"), kEmbers},
          {A, QStringLiteral("dota_portrait_animate"), QStringLiteral("0"), kPortrait},
          {V, QStringLiteral("setting.mat_vsync"), QStringLiteral("0"), kVsyncOff},
          {V, QStringLiteral("setting.fullscreen"), QStringLiteral("1"), kFullscreen},
          {L, QStringLiteral("-novid"), {}, kNovid},
          {L, QStringLiteral("-high"), {}, kHigh}}},
    };
    return list;
}

const OptimizerProfile* Optimizer::profile(const QString& id)
{
    for (const auto& p : profiles())
        if (p.id == id) return &p;
    return nullptr;
}

QString Optimizer::recommendedProfile(int tier)
{
    return tier <= 0 ? QStringLiteral("low_end") : (tier == 1 ? QStringLiteral("balanced") : QStringLiteral("max_quality"));
}

Optimizer::Optimizer(const DotaInstall& install)
    : m_cfgDir(install.cfgDir), m_valid(install.found && !install.cfgDir.isEmpty()) {}

QString Optimizer::autoexecPath() const { return m_cfgDir + QStringLiteral("/autoexec.cfg"); }
QString Optimizer::videoPath() const { return m_cfgDir + QStringLiteral("/video.txt"); }

QString Optimizer::cvarValue(const QString& autoexec, const QString& cvar)
{
    const QRegularExpression re(QStringLiteral(R"re(^\s*%1\s+"?([^"\s;]*)"?)re").arg(esc(cvar)),
                                QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
    QString last;
    auto it = re.globalMatch(autoexec);
    while (it.hasNext()) last = it.next().captured(1);
    return last;
}

QString Optimizer::stripManagedBlock(const QString& autoexec)
{
    const int b = autoexec.indexOf(kBegin);
    if (b < 0) return autoexec;
    int e = autoexec.indexOf(kEnd, b);
    if (e < 0) return autoexec.left(b);   // broken block: drop to end
    e = autoexec.indexOf(QLatin1Char('\n'), e);
    QString out = autoexec.left(b) + (e < 0 ? QString() : autoexec.mid(e + 1));
    while (out.endsWith(QLatin1String("\n\n"))) out.chop(1);
    return out;
}

QString Optimizer::replaceManagedBlock(const QString& autoexec, const QString& profileId,
                                       const QVector<OptimizerSetting>& cvars)
{
    QString base = stripManagedBlock(autoexec);
    if (!base.isEmpty() && !base.endsWith(QLatin1Char('\n'))) base += QLatin1Char('\n');
    QString block = kBegin + QStringLiteral(" (profile: %1). Lines inside this block are rewritten by the app.\n").arg(profileId);
    for (const auto& s : cvars)
        if (s.target == SettingTarget::Autoexec) block += QStringLiteral("%1 \"%2\"\n").arg(s.key, s.value);
    block += kEnd + QLatin1Char('\n');
    // Appended at the end so the managed values win over earlier user lines.
    return base + (base.isEmpty() ? QString() : QStringLiteral("\n")) + block;
}

QString Optimizer::setVideoKeys(const QString& videoTxt, const QVector<QPair<QString, QString>>& kv, int* updated,
                                QStringList* missing)
{
    QString out = videoTxt;
    int n = 0;
    for (const auto& [key, value] : kv) {
        const QRegularExpression re(QStringLiteral(R"re(("%1"\s+")([^"]*)("))re").arg(esc(key)),
                                    QRegularExpression::CaseInsensitiveOption);
        const auto m = re.match(out);
        if (!m.hasMatch()) {
            if (missing) *missing << key;
            continue;
        }
        out.replace(m.capturedStart(2), m.capturedLength(2), value);
        ++n;
    }
    if (updated) *updated = n;
    return out;
}

QVector<QPair<QString, QString>> Optimizer::currentVideoSettings() const
{
    QVector<QPair<QString, QString>> out;
    const QString txt = QString::fromUtf8(FileUtil::readFile(videoPath()));
    static const QRegularExpression re(QStringLiteral(R"re("(setting\.[^"]+)"\s+"([^"]*)")re"));
    auto it = re.globalMatch(txt);
    while (it.hasNext()) {
        const auto m = it.next();
        out.push_back({m.captured(1), m.captured(2)});
    }
    return out;
}

QVector<SettingChange> Optimizer::preview(const OptimizerProfile& p) const
{
    QVector<SettingChange> out;
    const QString autoexec = QString::fromUtf8(FileUtil::readFile(autoexecPath()));
    const QString video = QString::fromUtf8(FileUtil::readFile(videoPath()));
    for (const auto& s : p.settings) {
        SettingChange c;
        c.setting = s;
        switch (s.target) {
        case SettingTarget::Autoexec:
            c.current = cvarValue(autoexec, s.key);
            if (c.current.isEmpty()) c.note = T("game default");
            break;
        case SettingTarget::Video: {
            const QRegularExpression re(QStringLiteral(R"re("%1"\s+"([^"]*)")re").arg(esc(s.key)),
                                        QRegularExpression::CaseInsensitiveOption);
            const auto m = re.match(video);
            if (m.hasMatch()) c.current = m.captured(1);
            else {
                c.applicable = false;
                c.note = T("not present in video.txt — skipped");
            }
            break;
        }
        case SettingTarget::LaunchOption:
            c.note = T("copy to Steam launch options");
            break;
        }
        out << c;
    }
    return out;
}

QString Optimizer::launchOptionsFor(const OptimizerProfile& p)
{
    QStringList parts;
    for (const auto& s : p.settings)
        if (s.target == SettingTarget::LaunchOption) parts << (s.value.isEmpty() ? s.key : s.key + QLatin1Char(' ') + s.value);
    return parts.join(QLatin1Char(' '));
}

ApplyResult Optimizer::apply(const OptimizerProfile& p, BackupManager& backups, bool gameRunning,
                             const QSize* resolution) const
{
    ApplyResult r;
    r.launchOptions = launchOptionsFor(p);
    if (!m_valid) {
        r.error = T("Dota 2 installation not found. Set the game folder in Settings.");
        return r;
    }
    if (gameRunning) {
        r.error = T("Close Dota 2 first: the game rewrites its config files when it exits.");
        return r;
    }
    r.backupId = backups.backupFiles(QStringLiteral("Optimizer: %1").arg(QString::fromLatin1(p.name)),
                                     QStringLiteral("optimizer"), {autoexecPath(), videoPath()}, &r.error);
    if (!r.backupId) return r;

    // autoexec.cfg
    const QString autoexec = QString::fromUtf8(FileUtil::readFile(autoexecPath()));
    const QString newAutoexec = replaceManagedBlock(autoexec, p.id, p.settings);
    if (!FileUtil::writeFileAtomic(autoexecPath(), newAutoexec.toUtf8(), &r.error)) return r;
    for (const auto& s : p.settings)
        if (s.target == SettingTarget::Autoexec) ++r.written;

    // video.txt — existing keys only.
    if (QFile::exists(videoPath())) {
        QVector<QPair<QString, QString>> kv;
        for (const auto& s : p.settings)
            if (s.target == SettingTarget::Video) kv.push_back({s.key, s.value});
        if (resolution && resolution->isValid()) {
            kv.push_back({QStringLiteral("setting.defaultres"), QString::number(resolution->width())});
            kv.push_back({QStringLiteral("setting.defaultresheight"), QString::number(resolution->height())});
        }
        int updated = 0;
        QStringList missing;
        const QString video = setVideoKeys(QString::fromUtf8(FileUtil::readFile(videoPath())), kv, &updated, &missing);
        if (!FileUtil::writeFileAtomic(videoPath(), video.toUtf8(), &r.error)) return r;
        r.written += updated;
        r.skipped += int(missing.size());
    } else {
        for (const auto& s : p.settings)
            if (s.target == SettingTarget::Video) ++r.skipped;
    }
    r.ok = true;
    return r;
}

bool Optimizer::removeManagedBlock(BackupManager& backups, QString* error) const
{
    if (!m_valid) {
        if (error) *error = T("Dota 2 installation not found.");
        return false;
    }
    if (!QFile::exists(autoexecPath())) return true;
    if (!backups.backupFiles(QStringLiteral("Before removing optimizer settings"), QStringLiteral("optimizer"),
                             {autoexecPath()}, error))
        return false;
    const QString txt = QString::fromUtf8(FileUtil::readFile(autoexecPath()));
    return FileUtil::writeFileAtomic(autoexecPath(), stripManagedBlock(txt).toUtf8(), error);
}

bool Optimizer::restoreLastBackup(BackupManager& backups, QString* error) const
{
    // list() is newest first: restore the most recent optimizer backup.
    for (const auto& b : backups.list()) {
        if (b.kind != QLatin1String("optimizer")) continue;
        return backups.restore(b.id, error);
    }
    if (error) *error = T("No optimizer backup exists yet.");
    return false;
}

} // namespace d2cm
