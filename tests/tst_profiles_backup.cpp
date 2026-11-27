#include "TestUtil.h"
#include "backup/BackupManager.h"
#include "core/Database.h"
#include "core/SettingsStore.h"
#include "profiles/ProfileManager.h"

#include <QtTest>

using namespace d2cm;

class ProfileBackupTests : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    std::unique_ptr<Database> m_db;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<ProfileManager> m_pm;
    std::unique_ptr<BackupManager> m_bm;

private Q_SLOTS:
    void init()
    {
        static int n = 0;
        m_db = std::make_unique<Database>(QStringLiteral("pb-test"));
        QVERIFY(m_db->open(m_dir.filePath(QStringLiteral("pb%1.sqlite").arg(++n))));
        m_settings = std::make_unique<SettingsStore>(*m_db);
        m_pm = std::make_unique<ProfileManager>(*m_db, *m_settings);
        m_bm = std::make_unique<BackupManager>(*m_db, m_dir.filePath(QStringLiteral("backups%1").arg(n)));
        m_bm->setProfileManager(m_pm.get());
    }
    void cleanup()
    {
        m_bm.reset();
        m_pm.reset();
        m_settings.reset();
        m_db.reset();
    }

    void profileCrud()
    {
        const int def = m_pm->ensureDefault();
        QVERIFY(def > 0);
        QCOMPARE(m_pm->list().size(), 1);
        QCOMPARE(m_pm->active()->optimization(), QStringLiteral("balanced"));
        QString err;
        auto comp = m_pm->create(QStringLiteral("Competitive"), &err);
        QVERIFY2(comp, qPrintable(err));
        QVERIFY(!m_pm->create(QStringLiteral("competitive"), &err));   // case-insensitive unique
        QVERIFY(!m_pm->create(QStringLiteral("   "), &err));
        QVERIFY(m_pm->rename(*comp, QStringLiteral("Ranked"), &err));
        QVERIFY(!m_pm->rename(*comp, QStringLiteral("Default"), &err));

        QVERIFY(m_pm->setModEnabled(*comp, QStringLiteral("m.a"), true));
        QVERIFY(m_pm->setModEnabled(*comp, QStringLiteral("m.b"), true));
        QVERIFY(m_pm->setModEnabled(*comp, QStringLiteral("m.c"), true));
        QCOMPARE(m_pm->get(*comp)->modIds, QStringList({QStringLiteral("m.a"), QStringLiteral("m.b"), QStringLiteral("m.c")}));
        QVERIFY(m_pm->setModOrder(*comp, {QStringLiteral("m.c"), QStringLiteral("m.a"), QStringLiteral("m.b")}));
        QCOMPARE(m_pm->get(*comp)->modIds.first(), QStringLiteral("m.c"));
        QVERIFY(m_pm->setModEnabled(*comp, QStringLiteral("m.a"), false));
        QVERIFY(!m_pm->isModEnabled(*comp, QStringLiteral("m.a")));

        auto dup = m_pm->duplicate(*comp, QStringLiteral("Ranked copy"), &err);
        QVERIFY(dup);
        QCOMPARE(m_pm->get(*dup)->modIds, m_pm->get(*comp)->modIds);

        QSignalSpy active(m_pm.get(), &ProfileManager::activeChanged);
        QVERIFY(m_pm->setActive(*dup));
        QCOMPARE(active.count(), 1);
        QVERIFY(m_pm->remove(*dup, &err));
        QVERIFY(m_pm->activeId() != *dup);   // falls back to another profile
        QVERIFY(m_pm->remove(*comp, &err));
        QVERIFY(!m_pm->remove(def, &err));   // last profile stays
    }

    void exportImport()
    {
        m_pm->ensureDefault();
        auto id = m_pm->create(QStringLiteral("Visual"));
        QJsonObject d;
        d[QLatin1String("optimization")] = QStringLiteral("max_quality");
        m_pm->setData(*id, d);
        m_pm->setModOrder(*id, {QStringLiteral("x.1"), QStringLiteral("x.2")});
        const QByteArray json = m_pm->exportProfile(*id, [](const QString&) { return QStringLiteral("1.0.0"); });
        QStringList missing;
        QString err;
        auto imported = m_pm->importProfile(json, &err, [](const QString& m) { return m == QLatin1String("x.1"); }, &missing);
        QVERIFY2(imported, qPrintable(err));
        QCOMPARE(m_pm->get(*imported)->name, QStringLiteral("Visual (2)"));
        QCOMPARE(m_pm->get(*imported)->modIds, QStringList{QStringLiteral("x.1")});
        QCOMPARE(missing, QStringList{QStringLiteral("x.2")});
        QCOMPARE(m_pm->get(*imported)->optimization(), QStringLiteral("max_quality"));
        QVERIFY(!m_pm->importProfile("{\"format\":\"other\"}", &err));
    }

    void fileBackupRestore()
    {
        const QString a = m_dir.filePath(QStringLiteral("cfg/autoexec.cfg"));
        const QString b = m_dir.filePath(QStringLiteral("cfg/new.cfg"));
        testutil::write(a, "original");
        QFile::remove(b);
        QString err;
        auto id = m_bm->backupFiles(QStringLiteral("test"), QStringLiteral("optimizer"), {a, b}, &err);
        QVERIFY2(id, qPrintable(err));
        QVERIFY(m_bm->verify(*id));
        testutil::write(a, "changed");
        testutil::write(b, "created later");
        QVERIFY2(m_bm->restore(*id, &err), qPrintable(err));
        QCOMPARE(FileUtil::readFile(a), QByteArray("original"));
        QVERIFY(!QFile::exists(b));   // did not exist at backup time
        // A pre-restore backup was made, so the restore can be undone.
        const auto pre = m_bm->latest(QStringLiteral("pre-restore"));
        QVERIFY(pre);
        QVERIFY(m_bm->restore(pre->id, &err, false));
        QCOMPARE(FileUtil::readFile(a), QByteArray("changed"));
        QCOMPARE(FileUtil::readFile(b), QByteArray("created later"));
    }

    void tamperedBackupIsRefused()
    {
        const QString a = m_dir.filePath(QStringLiteral("t/file.txt"));
        testutil::write(a, "v1");
        auto id = m_bm->backupFiles(QStringLiteral("t"), QStringLiteral("config"), {a});
        QVERIFY(id);
        const auto info = m_bm->get(*id);
        testutil::write(info->dir + QLatin1Char('/') + info->entries.first().stored, "evil");
        QStringList problems;
        QVERIFY(!m_bm->verify(*id, &problems));
        QString err;
        testutil::write(a, "current");
        QVERIFY(!m_bm->restore(*id, &err));
        QCOMPARE(FileUtil::readFile(a), QByteArray("current"));
        QVERIFY(m_bm->remove(*id, &err));
        QVERIFY(!QDir(info->dir).exists());
    }

    void profileBackupRestore()
    {
        m_pm->ensureDefault();
        auto id = m_pm->create(QStringLiteral("Hero"));
        m_pm->setModOrder(*id, {QStringLiteral("a"), QStringLiteral("b")});
        QString err;
        auto bid = m_bm->backupProfiles(QStringLiteral("snap"), &err);
        QVERIFY2(bid, qPrintable(err));
        m_pm->setModOrder(*id, {});
        QVERIFY2(m_bm->restore(*bid, &err), qPrintable(err));
        const auto p = m_pm->byName(QStringLiteral("Hero"));
        QVERIFY(p);
        QCOMPARE(p->id, *id);   // restored in place
        QCOMPARE(p->modIds, QStringList({QStringLiteral("a"), QStringLiteral("b")}));
        QCOMPARE(m_pm->list().size(), 2);
    }
};

QObject* makeProfileBackupTests() { return new ProfileBackupTests; }
#include "tst_profiles_backup.moc"
