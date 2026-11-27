#include "core/AppPaths.h"
#include "core/I18n.h"
#include "core/Logger.h"
#include "core/SettingsStore.h"
#include "mods/ModManifest.h"
#include "ui/AppContext.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QTimer>

int main(int argc, char* argv[])
{
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("D2CosmeticManager"));
    QApplication::setOrganizationName(QStringLiteral("D2CosmeticManager"));
    QApplication::setApplicationVersion(QStringLiteral(D2CM_VERSION));

    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("Cosmetic library, VPK tools and FPS optimizer for Dota 2"));
    cli.addHelpOption();
    cli.addVersionOption();
    QCommandLineOption dataDir(QStringLiteral("data-dir"), QStringLiteral("Use a custom data directory (portable mode)."),
                               QStringLiteral("path"));
    QCommandLineOption lang(QStringLiteral("lang"), QStringLiteral("Interface language (en, ru)."), QStringLiteral("code"));
    QCommandLineOption page(QStringLiteral("page"), QStringLiteral("Open a page by index (0-11)."), QStringLiteral("n"));
    QCommandLineOption importOpt(QStringLiteral("import"), QStringLiteral("Import a mod folder (with mod.json) or .vpk into the library and exit."),
                                 QStringLiteral("path"));
    QCommandLineOption gameOpt(QStringLiteral("game-dir"), QStringLiteral("Set the Dota 2 folder (\"dota 2 beta\")."), QStringLiteral("path"));
    QCommandLineOption shot(QStringLiteral("screenshot"), QStringLiteral("Render the selected page to an image and exit (for docs)."),
                            QStringLiteral("file"));
    cli.addOptions({dataDir, lang, page, importOpt, gameOpt, shot});
    cli.process(app);
    if (cli.isSet(dataDir)) d2cm::AppPaths::setRootOverride(cli.value(dataDir));

    d2cm::AppPaths::ensureAll();
    d2cm::Logger::install();
    qInfo() << "D2 Cosmetic Manager" << D2CM_VERSION << "starting; data dir" << d2cm::AppPaths::root();

    d2cm::Theme::apply(app);

    d2cm::AppContext ctx;
    QString error;
    if (!ctx.initialize(&error)) {
        QMessageBox::critical(nullptr, QStringLiteral("D2 Cosmetic Manager"),
                              QStringLiteral("Could not initialise the application data:\n%1").arg(error));
        return 1;
    }

    if (cli.isSet(gameOpt)) ctx.settings().setValue(d2cm::SettingsStore::kDotaPathOverride, cli.value(gameOpt));
    if (cli.isSet(importOpt)) {
        int failures = 0;
        for (const QString& p : cli.values(importOpt)) {
            QString err;
            const bool isVpk = p.endsWith(QLatin1String(".vpk"), Qt::CaseInsensitive);
            const auto id = isVpk ? ctx.library().importVpk(p, d2cm::ModManifest{}, &err) : ctx.library().importFolder(p, &err);
            if (id) qInfo().noquote() << "Imported" << *id;
            else { qWarning().noquote() << "Import failed for" << p << ":" << err; ++failures; }
        }
        return failures == 0 ? 0 : 2;
    }

    d2cm::I18n& i18n = d2cm::I18n::instance();
    QString code = cli.isSet(lang) ? cli.value(lang) : ctx.settings().string(d2cm::SettingsStore::kLanguage);
    if (code.isEmpty()) code = i18n.systemDefault();
    i18n.setLanguage(code);

    d2cm::MainWindow w(ctx);
    w.show();
    if (cli.isSet(page)) w.navigate(cli.value(page).toInt());

    // Background work after the window is visible.
    QTimer::singleShot(0, &ctx, [&ctx] {
        ctx.refreshInstall();
        ctx.loadHardware();
        if (ctx.settings().boolean(d2cm::SettingsStore::kCheckUpdatesOnStart, false) &&
            !ctx.settings().string(d2cm::SettingsStore::kUpdateManifestUrl).isEmpty())
            ctx.updates().checkForAppUpdate(QStringLiteral(D2CM_VERSION));
    });
    if (cli.isSet(shot)) {
        // Give background detection time to finish, then grab the window.
        const QString file = cli.value(shot);
        QTimer::singleShot(2500, &w, [&w, file] {
            w.grab().save(file);
            QApplication::quit();
        });
    }
    return app.exec();
}
