#include "TestUtil.h"
#include "core/Database.h"
#include "update/UpdateManager.h"

#include <QtTest>

using namespace d2cm;

class UpdateTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void releaseValidation()
    {
        QJsonObject o;
        o[QLatin1String("version")] = QStringLiteral("1.2.0");
        o[QLatin1String("url")] = QStringLiteral("https://example.com/setup.exe");
        o[QLatin1String("sha256")] = QString(64, QLatin1Char('a'));
        QVERIFY(ReleaseInfo::fromJson(o).isValid());
        o[QLatin1String("url")] = QStringLiteral("http://example.com/setup.exe");
        QString why;
        QVERIFY(!ReleaseInfo::fromJson(o).isValid(&why));
        QVERIFY(why.contains(QLatin1String("HTTPS")));
        o[QLatin1String("url")] = QStringLiteral("https://example.com/setup.exe");
        o[QLatin1String("sha256")] = QStringLiteral("abc");
        QVERIFY(!ReleaseInfo::fromJson(o).isValid());
        QVERIFY(UpdateManager::isNewer(QStringLiteral("1.0.1"), QStringLiteral("1.0.0")));
        QVERIFY(!UpdateManager::isNewer(QStringLiteral("1.0.0"), QStringLiteral("1.0.0")));
        QVERIFY(!UpdateManager::isNewer(QStringLiteral("1.0.0-rc1"), QStringLiteral("1.0.0")));
    }

    void fileVerification()
    {
        QTemporaryDir dir;
        const QString f = dir.filePath(QStringLiteral("pkg.bin"));
        testutil::write(f, "payload");
        const QString good = FileUtil::sha256(QByteArray("payload"));
        QString err;
        QVERIFY(UpdateManager::verifyFile(f, good, 7, &err));
        QVERIFY(UpdateManager::verifyFile(f, good.toUpper(), 0, &err));
        QVERIFY(!UpdateManager::verifyFile(f, good, 8, &err));
        QVERIFY(!UpdateManager::verifyFile(f, QString(64, QLatin1Char('0')), 0, &err));
        QVERIFY(err.contains(QLatin1String("SHA-256")));
    }

    void refusesInsecureSources()
    {
        QTemporaryDir dir;
        Database db(QStringLiteral("upd-test"));
        QVERIFY(db.open(dir.filePath(QStringLiteral("u.sqlite"))));
        UpdateManager um(db, dir.filePath(QStringLiteral("dl")));
        QSignalSpy failed(&um, &UpdateManager::failed);
        um.checkForAppUpdate(QStringLiteral("1.0.0"));   // no URL configured
        QCOMPARE(failed.count(), 1);
        um.setManifestUrl(QUrl(QStringLiteral("http://example.com/m.json")));
        um.checkForAppUpdate(QStringLiteral("1.0.0"));
        QCOMPARE(failed.count(), 2);
        QVERIFY(failed.last().first().toString().contains(QLatin1String("HTTPS")));
        ReleaseInfo bad;
        bad.version = QStringLiteral("2.0.0");
        bad.url = QUrl(QStringLiteral("https://example.com/x.exe"));
        um.downloadRelease(bad);   // no sha256
        QCOMPARE(failed.count(), 3);
        QVERIFY(um.downloads().isEmpty());
    }

    void gameVersionTracking()
    {
        QTemporaryDir dir;
        Database db(QStringLiteral("gv-test"));
        QVERIFY(db.open(dir.filePath(QStringLiteral("g.sqlite"))));
        UpdateManager um(db, dir.filePath(QStringLiteral("dl")));
        QSignalSpy changed(&um, &UpdateManager::gameVersionChanged);
        QVERIFY(!um.noteGameVersion(QStringLiteral("6600")));   // first sighting
        QVERIFY(!um.noteGameVersion(QStringLiteral("6600")));
        QString prev;
        QVERIFY(um.noteGameVersion(QStringLiteral("6620"), &prev));
        QCOMPARE(prev, QStringLiteral("6600"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().at(1).toString(), QStringLiteral("6620"));
    }
};

QObject* makeUpdateTests() { return new UpdateTests; }
#include "tst_update.moc"
