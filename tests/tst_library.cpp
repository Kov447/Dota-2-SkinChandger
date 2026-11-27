#include "TestUtil.h"
#include "core/Database.h"
#include "mods/ModLibrary.h"
#include "mods/ModManifest.h"
#include "mods/ModPackager.h"
#include "vpk/VpkArchive.h"
#include "vpk/VpkWriter.h"

#include <QJsonArray>
#include <QtTest>

using namespace d2cm;

class LibraryTests : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    std::unique_ptr<Database> m_db;
    std::unique_ptr<ModLibrary> m_lib;

private Q_SLOTS:
    void init()
    {
        m_db = std::make_unique<Database>(QStringLiteral("lib-test"));
        QVERIFY(m_db->open(m_dir.filePath(QStringLiteral("lib%1.sqlite").arg(QDateTime::currentMSecsSinceEpoch()))));
        m_lib = std::make_unique<ModLibrary>(*m_db, m_dir.filePath(QStringLiteral("library%1").arg(QDateTime::currentMSecsSinceEpoch())));
    }
    void cleanup()
    {
        m_lib.reset();
        m_db.reset();
    }

    void manifestValidation()
    {
        ModManifest m;
        m.id = QStringLiteral("Bad Id!");
        m.version = QStringLiteral("x");
        m.category = QStringLiteral("nope");
        m.content = QStringLiteral("../outside");
        m.updateUrl = QStringLiteral("http://insecure");
        const QStringList e = m.validate();
        QVERIFY(e.size() >= 5);
        QCOMPARE(ModManifest::makeId(QStringLiteral("My Cool Mod!!")), QStringLiteral("my-cool-mod"));
        ModManifest ok = ModManifest::fromJson(testutil::manifest(QStringLiteral("a.b")));
        QVERIFY(ok.validate().isEmpty());
        // JSON round trip
        ok.dependencies.push_back({QStringLiteral("x.y"), QStringLiteral("1.2.0")});
        ok.previewImages = {QStringLiteral("p/1.png")};
        const ModManifest back = ModManifest::fromJson(ok.toJson());
        QCOMPARE(back.dependencies.size(), 1);
        QCOMPARE(back.dependencies.first().minVersion, QStringLiteral("1.2.0"));
        QCOMPARE(back.previewImages, ok.previewImages);
    }

    void importFolderAndVersions()
    {
        const QString src = testutil::makeModFolder(m_dir.filePath(QStringLiteral("src")), testutil::manifest(QStringLiteral("demo.rain")),
                                                    {{QStringLiteral("Particles/Rain.vpcf_c"), "v1"}});
        QSignalSpy changed(m_lib.get(), &ModLibrary::changed);
        QString err;
        auto id = m_lib->importFolder(src, &err);
        QVERIFY2(id, qPrintable(err));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(m_lib->count(), 1);
        auto files = m_lib->files(*id);
        QCOMPARE(files.size(), 1);
        QCOMPARE(files.first().path, QStringLiteral("particles/rain.vpcf_c"));   // normalised
        QCOMPARE(m_lib->readFile(*m_lib->get(*id), QStringLiteral("particles/rain.vpcf_c")), QByteArray("v1"));

        // Same version again is refused.
        QVERIFY(!m_lib->importFolder(src, &err));

        // Newer version becomes active; old one is kept.
        const QString src2 = testutil::makeModFolder(m_dir.filePath(QStringLiteral("src")),
                                                     testutil::manifest(QStringLiteral("demo.rain"), QStringLiteral("weather"), QStringLiteral("1.1.0")),
                                                     {{QStringLiteral("particles/rain.vpcf_c"), "v2"}});
        QVERIFY(m_lib->importFolder(src2, &err));
        QCOMPARE(m_lib->versions(*id), QStringList({QStringLiteral("1.1.0"), QStringLiteral("1.0.0")}));
        QCOMPARE(m_lib->activeVersion(*id), QStringLiteral("1.1.0"));
        QCOMPARE(m_lib->count(), 1);

        // Rollback
        QVERIFY(m_lib->setActiveVersion(*id, QStringLiteral("1.0.0")));
        QCOMPARE(m_lib->readFile(*m_lib->get(*id), QStringLiteral("particles/rain.vpcf_c")), QByteArray("v1"));

        // Remove active version -> falls back to remaining one.
        QVERIFY(m_lib->removeVersion(*id, QStringLiteral("1.0.0"), &err));
        QCOMPARE(m_lib->activeVersion(*id), QStringLiteral("1.1.0"));
        QVERIFY(m_lib->remove(*id, &err));
        QCOMPARE(m_lib->count(), 0);
        QVERIFY(!QDir(m_lib->root() + QStringLiteral("/demo.rain")).exists());
    }

    void importRejectsInvalid()
    {
        QString err;
        QVERIFY(!m_lib->importFolder(m_dir.filePath(QStringLiteral("missing")), &err));
        QJsonObject m = testutil::manifest(QStringLiteral("demo.bad"));
        m[QLatin1String("content")] = QStringLiteral("../../etc");
        const QString src = testutil::makeModFolder(m_dir.filePath(QStringLiteral("src")), m, {{QStringLiteral("a.txt"), "x"}});
        QVERIFY(!m_lib->importFolder(src, &err));
        QVERIFY(err.contains(QLatin1String("relative")));
        // Empty content
        const QString empty = testutil::makeModFolder(m_dir.filePath(QStringLiteral("src")), testutil::manifest(QStringLiteral("demo.empty")), {});
        QVERIFY(!m_lib->importFolder(empty, &err));
        QCOMPARE(m_lib->count(), 0);
    }

    void importVpkAndFavorites()
    {
        VpkWriter w;
        w.addFile(QStringLiteral("models/courier/donkey.vmdl_c"), "donkey");
        const QString vpk = m_dir.filePath(QStringLiteral("My Courier.vpk"));
        QVERIFY(w.write(vpk));
        ModManifest meta;
        meta.category = QStringLiteral("courier");
        QString err;
        auto id = m_lib->importVpk(vpk, meta, &err);
        QVERIFY2(id, qPrintable(err));
        QCOMPARE(*id, QStringLiteral("my-courier"));
        const auto rec = m_lib->get(*id);
        QVERIFY(QFile::exists(rec->vpkPath()));
        QCOMPARE(m_lib->readFile(*rec, QStringLiteral("models/courier/donkey.vmdl_c")), QByteArray("donkey"));
        QVERIFY(!m_lib->isFavorite(*id));
        m_lib->setFavorite(*id, true);
        QVERIFY(m_lib->get(*id)->favorite);
        // Metadata edit persists to DB and mod.json
        ModManifest edited = rec->manifest;
        edited.name = QStringLiteral("Golden Donkey");
        edited.hero.clear();
        QVERIFY2(m_lib->updateMetadata(edited, &err), qPrintable(err));
        QCOMPARE(m_lib->get(*id)->manifest.name, QStringLiteral("Golden Donkey"));
        QVERIFY(FileUtil::readFile(rec->installDir + QStringLiteral("/mod.json")).contains("Golden Donkey"));
    }

    void packagerPriority()
    {
        QString err;
        const QString a = testutil::makeModFolder(m_dir.filePath(QStringLiteral("pa")), testutil::manifest(QStringLiteral("p.a")),
                                                  {{QStringLiteral("shared.txt"), "A"}, {QStringLiteral("a.txt"), "only a"}});
        const QString b = testutil::makeModFolder(m_dir.filePath(QStringLiteral("pb")), testutil::manifest(QStringLiteral("p.b")),
                                                  {{QStringLiteral("shared.txt"), "B"}});
        QVERIFY(m_lib->importFolder(a, &err));
        QVERIFY(m_lib->importFolder(b, &err));
        ModPackager p(*m_lib);
        const QString out = m_dir.filePath(QStringLiteral("combined.vpk"));
        const PackResult r = p.pack({*m_lib->get(QStringLiteral("p.b")), *m_lib->get(QStringLiteral("p.a"))}, out);
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.fileCount, 2);
        QCOMPARE(r.overrides.size(), 1);
        QCOMPARE(r.overrides.first().winner, QStringLiteral("p.b"));
        VpkArchive v;
        QVERIFY(v.open(out));
        QCOMPARE(v.read(*v.find(QStringLiteral("shared.txt"))), QByteArray("B"));
        QVERIFY(v.verify().ok());
    }
};

QObject* makeLibraryTests() { return new LibraryTests; }
#include "tst_library.moc"
