#include "TestUtil.h"
#include "core/Database.h"
#include "core/I18n.h"
#include "core/KeyValues.h"
#include "core/SemVer.h"
#include "core/SettingsStore.h"
#include "game/DotaLocator.h"
#include "game/HeroCatalog.h"

#include <QtTest>

using namespace d2cm;

class CoreTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void keyValuesParse()
    {
        const QString txt = QStringLiteral(
            "// comment\n\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n"
            "\t\t\"apps\" { \"570\" \"123\" }\n\t}\n\t\"1\" { path \"D:\\\\Games\" } [$WIN32]\n"
            "\t\"quoted\" \"a \\\"b\\\" c\"\n}\n");
        QString err;
        const auto root = KeyValues::parse(txt, &err);
        QVERIFY2(root, qPrintable(err));
        const KeyValues* lf = root->child(QStringLiteral("LibraryFolders"));
        QVERIFY(lf);
        QCOMPARE(lf->children.size(), 3);
        QCOMPARE(lf->child(QStringLiteral("0"))->get(QStringLiteral("path")), QStringLiteral("C:\\Program Files (x86)\\Steam"));
        QCOMPARE(lf->find(QStringLiteral("0/apps"))->get(QStringLiteral("570")), QStringLiteral("123"));
        QCOMPARE(lf->child(QStringLiteral("1"))->get(QStringLiteral("path")), QStringLiteral("D:\\Games"));
        QCOMPARE(lf->get(QStringLiteral("quoted")), QStringLiteral("a \"b\" c"));
        // Round trip
        const auto again = KeyValues::parse(root->serialize());
        QVERIFY(again);
        QCOMPARE(again->find(QStringLiteral("libraryfolders/1"))->get(QStringLiteral("path")), QStringLiteral("D:\\Games"));
    }

    void keyValuesErrors()
    {
        QString err;
        QVERIFY(!KeyValues::parse(QStringLiteral("\"a\" { \"b\" \"c\" "), &err));
        QVERIFY(!err.isEmpty());
        QVERIFY(!KeyValues::parse(QStringLiteral("}"), &err));
        QVERIFY(!KeyValues::parse(QStringLiteral("\"unterminated"), &err));
    }

    void semver()
    {
        QVERIFY(SemVer::parse(QStringLiteral("1.2.3")) < SemVer::parse(QStringLiteral("1.10.0")));
        QVERIFY(SemVer::parse(QStringLiteral("2.0.0-beta")) < SemVer::parse(QStringLiteral("2.0.0")));
        QVERIFY(SemVer::parse(QStringLiteral("7.37")) == SemVer::parse(QStringLiteral("7.37.0")));
        QVERIFY(!SemVer::parse(QStringLiteral("abc")).valid);
        QCOMPARE(SemVer::parse(QStringLiteral("v1.4")).toString(), QStringLiteral("1.4.0"));
    }

    void databaseAndSettings()
    {
        QTemporaryDir dir;
        Database db(QStringLiteral("core-test"));
        QString err;
        QVERIFY2(db.open(dir.filePath(QStringLiteral("t.sqlite")), &err), qPrintable(err));
        QCOMPARE(db.schemaVersion(), Database::kSchemaVersion);
        SettingsStore s(db);
        QSignalSpy spy(&s, &SettingsStore::changed);
        s.setValue(QStringLiteral("a"), true);
        QVERIFY(s.boolean(QStringLiteral("a")));
        s.setValue(QStringLiteral("a"), false);
        QVERIFY(!s.boolean(QStringLiteral("a"), true));
        s.setValue(QStringLiteral("b"), QStringLiteral("x"));
        QCOMPARE(s.string(QStringLiteral("b")), QStringLiteral("x"));
        s.remove(QStringLiteral("b"));
        QCOMPARE(s.string(QStringLiteral("b"), QStringLiteral("fallback")), QStringLiteral("fallback"));
        QCOMPARE(spy.count(), 4);
        // Re-opening keeps data and does not re-run migrations.
        db.close();
        QVERIFY(db.open(dir.filePath(QStringLiteral("t.sqlite")), &err));
        QVERIFY(!SettingsStore(db).boolean(QStringLiteral("a"), true));
    }

    void i18nDictionaries()
    {
        QHash<QString, QString> ru;
        QVERIFY(I18n::instance().loadDictionary(QStringLiteral(D2CM_SOURCE_DIR "/resources/i18n/ru.json"), &ru));
        QVERIFY2(ru.size() > 300, "Russian dictionary looks incomplete");
        for (auto it = ru.begin(); it != ru.end(); ++it) {
            // Placeholders must survive translation.
            for (int n = 1; n <= 9; ++n) {
                const QString ph = QStringLiteral("%%1").arg(n);
                QVERIFY2(it.key().contains(ph) == it.value().contains(ph),
                         qPrintable(QStringLiteral("placeholder %1 mismatch in: %2").arg(ph, it.key())));
            }
        }
        I18n::instance().setLanguage(QStringLiteral("xx"));
        QCOMPARE(I18n::instance().language(), QStringLiteral("en"));
    }

    void heroCatalog()
    {
        HeroCatalog c;
        QVERIFY(c.loadFromText(QStringLiteral(
            "\"DOTAHeroes\" { \"Version\" \"1\" \"npc_dota_hero_base\" { } "
            "\"npc_dota_hero_queenofpain\" { \"workshop_guide_name\" \"Queen of Pain\" \"AttributePrimary\" \"DOTA_ATTRIBUTE_INTELLECT\" \"Role\" \"Carry,Nuker\" } "
            "\"npc_dota_hero_axe\" { \"AttributePrimary\" \"DOTA_ATTRIBUTE_STRENGTH\" } }")));
        QCOMPARE(c.heroes().size(), 2);
        QCOMPARE(c.heroes().first().displayName, QStringLiteral("Axe"));
        const HeroInfo* q = c.byShortName(QStringLiteral("npc_dota_hero_queenofpain"));
        QVERIFY(q);
        QCOMPARE(q->displayName, QStringLiteral("Queen of Pain"));
        QCOMPARE(q->primaryAttribute, QStringLiteral("Intelligence"));
        QCOMPARE(q->roles, QStringList({QStringLiteral("Carry"), QStringLiteral("Nuker")}));
        QCOMPARE(HeroCatalog::prettify(QStringLiteral("phantom_assassin")), QStringLiteral("Phantom Assassin"));
    }

    void dotaLocator()
    {
        QTemporaryDir dir;
        const QString install = testutil::makeFakeInstall(dir.path());
        DotaInstall i = DotaLocator::locate(install + QStringLiteral("/game/dota"));
        QVERIFY2(i.found, qPrintable(i.error));
        QCOMPARE(i.clientVersion, QStringLiteral("6620"));
        QCOMPARE(i.patchVersion, QStringLiteral("7.39"));
        QCOMPARE(i.buildId, QStringLiteral("123456"));
        QCOMPARE(i.versionKey(), QStringLiteral("6620"));
        QCOMPARE(i.searchPaths, QStringList({QStringLiteral("Game dota"), QStringLiteral("Game core")}));
        QVERIFY(i.cfgDir.endsWith(QLatin1String("game/dota/cfg")));
        const DotaInstall bad = DotaLocator::locate(dir.path() + QStringLiteral("/nothing"));
        QVERIFY(!bad.found || bad.installDir != dir.path());
    }

    void fileUtil()
    {
        QCOMPARE(FileUtil::normalizeResourcePath(QStringLiteral("\\Models//Heroes\\Axe.VMDL_C")), QStringLiteral("models/heroes/axe.vmdl_c"));
        QCOMPARE(FileUtil::sanitizeFileName(QStringLiteral("../evil/../name")), QStringLiteral("_evil_.._name"));
        QCOMPARE(FileUtil::sha256(QByteArray("abc")),
                 QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        QTemporaryDir dir;
        QVERIFY(FileUtil::isInside(dir.path(), dir.path() + QStringLiteral("/a/b")));
        QVERIFY(!FileUtil::isInside(dir.path() + QStringLiteral("/a"), dir.path() + QStringLiteral("/ab")));
    }
};

QObject* makeCoreTests() { return new CoreTests; }
#include "tst_core.moc"
