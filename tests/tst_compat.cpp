#include "TestUtil.h"
#include "compat/CompatibilityEngine.h"
#include "core/Database.h"

#include <QJsonArray>
#include <QtTest>

using namespace d2cm;

class CompatTests : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    std::unique_ptr<Database> m_db;
    std::unique_ptr<ModLibrary> m_lib;

    ModRecord add(QJsonObject m, const QMap<QString, QByteArray>& files)
    {
        QString err;
        const auto id = m_lib->importFolder(testutil::makeModFolder(m_dir.filePath(QStringLiteral("src")), m, files), &err);
        if (!id) qFatal("import failed: %s", qPrintable(err));
        return *m_lib->get(*id);
    }
    static const ModCompat* find(const CompatReport& r, const QString& id)
    {
        for (const auto& m : r.mods)
            if (m.modId == id) return &m;
        return nullptr;
    }
    static bool hasIssue(const ModCompat* m, CompatStatus s, bool advisory = false)
    {
        for (const auto& i : m->issues)
            if (i.status == s && i.advisory == advisory) return true;
        return false;
    }

private Q_SLOTS:
    void initTestCase()
    {
        m_db = std::make_unique<Database>(QStringLiteral("compat-test"));
        QVERIFY(m_db->open(m_dir.filePath(QStringLiteral("c.sqlite"))));
        m_lib = std::make_unique<ModLibrary>(*m_db, m_dir.filePath(QStringLiteral("library")));
    }
    void cleanupTestCase()
    {
        m_lib.reset();
        m_db.reset();
    }

    void fullScenario()
    {
        auto ver = [](QJsonObject o, const QString& v) { o[QLatin1String("gameVersion")] = v; return o; };
        const ModRecord ok = add(ver(testutil::manifest(QStringLiteral("c.ok")), QStringLiteral("6620")),
                                 {{QStringLiteral("particles/ok.vpcf_c"), "ok"}});
        const ModRecord a = add(ver(testutil::manifest(QStringLiteral("c.a")), QStringLiteral("6620")),
                                {{QStringLiteral("particles/rain.vpcf_c"), "A"}, {QStringLiteral("dup.txt"), "same"}});
        const ModRecord b = add(ver(testutil::manifest(QStringLiteral("c.b")), QStringLiteral("6620")),
                                {{QStringLiteral("particles/rain.vpcf_c"), "B"}, {QStringLiteral("dup.txt"), "same"}});
        const ModRecord old = add(ver(testutil::manifest(QStringLiteral("c.old")), QStringLiteral("6500")),
                                  {{QStringLiteral("old.txt"), "x"}});
        const ModRecord unknown = add(testutil::manifest(QStringLiteral("c.unknown")), {{QStringLiteral("u.txt"), "x"}});
        QJsonObject depM = ver(testutil::manifest(QStringLiteral("c.dep")), QStringLiteral("6620"));
        depM[QLatin1String("dependencies")] = QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("c.missing")}},
                                                         QJsonObject{{QStringLiteral("id"), QStringLiteral("c.ok")},
                                                                     {QStringLiteral("minVersion"), QStringLiteral("2.0.0")}}};
        const ModRecord dep = add(depM, {{QStringLiteral("d.txt"), "x"}});
        const ModRecord unsafe = add(ver(testutil::manifest(QStringLiteral("c.unsafe"), QStringLiteral("other")), QStringLiteral("6620")),
                                     {{QStringLiteral("scripts/items/items_game.txt"), "x"}, {QStringLiteral("bin/hack.dll"), "x"}});
        QJsonObject declM = ver(testutil::manifest(QStringLiteral("c.decl")), QStringLiteral("6620"));
        declM[QLatin1String("conflicts")] = QJsonArray{QStringLiteral("c.ok")};
        const ModRecord decl = add(declM, {{QStringLiteral("decl.txt"), "x"}});

        CompatibilityEngine e(*m_lib);
        e.setGameVersion(QStringLiteral("6620"));
        const CompatReport r = e.analyze({ok, a, b, old, unknown, dep, unsafe, decl});

        QCOMPARE(find(r, QStringLiteral("c.ok"))->status, CompatStatus::Conflict);   // declared by c.decl
        QCOMPARE(find(r, QStringLiteral("c.a"))->status, CompatStatus::Conflict);
        QVERIFY(hasIssue(find(r, QStringLiteral("c.a")), CompatStatus::Compatible, true));   // identical dup.txt is advisory
        QCOMPARE(find(r, QStringLiteral("c.b"))->status, CompatStatus::Conflict);
        QCOMPARE(find(r, QStringLiteral("c.old"))->status, CompatStatus::Outdated);
        QCOMPARE(find(r, QStringLiteral("c.unknown"))->status, CompatStatus::Unknown);
        QCOMPARE(find(r, QStringLiteral("c.dep"))->status, CompatStatus::MissingDependency);
        int depIssues = 0;
        for (const auto& i : find(r, QStringLiteral("c.dep"))->issues)
            if (i.status == CompatStatus::MissingDependency) ++depIssues;
        QCOMPARE(depIssues, 2);   // missing + too old
        QCOMPARE(find(r, QStringLiteral("c.unsafe"))->status, CompatStatus::Unsafe);
        QCOMPARE(r.worst(), CompatStatus::Unsafe);
        QCOMPARE(r.countWith(CompatStatus::Conflict), 4);

        // Reports render
        QVERIFY(r.toHtml().contains(QLatin1String("c.unsafe")));
        QVERIFY(r.toText().contains(QLatin1String("c.old")));
        QVERIFY(QJsonDocument::fromJson(r.toJson()).object().value(QLatin1String("mods")).toArray().size() == 8);

        // Alone, the OK mod is compatible.
        const CompatReport alone = e.analyze({ok});
        QCOMPARE(alone.mods.first().status, CompatStatus::Compatible);

        // Game index: a mod replacing nothing is flagged.
        e.setGamePaths({QStringLiteral("particles/rain.vpcf_c")});
        const CompatReport idx = e.analyze({ok, a});
        QCOMPARE(find(idx, QStringLiteral("c.ok"))->status, CompatStatus::Outdated);
        QVERIFY(hasIssue(find(idx, QStringLiteral("c.a")), CompatStatus::Compatible, true));   // dup.txt is "new"

        // Game version unknown -> Unknown
        CompatibilityEngine e2(*m_lib);
        QCOMPARE(e2.analyze({ok}).mods.first().status, CompatStatus::Unknown);
    }

    void pathRules()
    {
        QVERIFY(!CompatibilityEngine::classifyPath(QStringLiteral("models/heroes/axe/axe.vmdl_c")).title.size());
        QVERIFY(!CompatibilityEngine::classifyPath(QStringLiteral("particles/units/heroes/hero_lina/fire.vpcf_c")).title.size());
        for (const char* p : {"scripts/npc/npc_heroes.txt", "gameinfo.gi", "dota.signatures", "x/y.dll", "cfg/autoexec.cfg",
                              "maps/dota.vpk", "panorama/scripts/hud.vjs_c", "scripts/vscripts/a.lua", "gameinfo_branchspecific.gi"})
            QVERIFY2(!CompatibilityEngine::classifyPath(QString::fromLatin1(p)).title.isEmpty(), p);
    }

    void integrity()
    {
        const ModRecord rec = add(testutil::manifest(QStringLiteral("c.integrity")), {{QStringLiteral("f.txt"), "original"}});
        CompatibilityEngine e(*m_lib);
        bool ok = false;
        e.verifyIntegrity(rec, &ok);
        QVERIFY(ok);
        testutil::write(rec.contentRoot() + QStringLiteral("/f.txt"), "tampered");
        const CompatIssue i = e.verifyIntegrity(rec, &ok);
        QVERIFY(!ok);
        QCOMPARE(i.paths, QStringList{QStringLiteral("f.txt")});
    }
};

QObject* makeCompatTests() { return new CompatTests; }
#include "tst_compat.moc"
