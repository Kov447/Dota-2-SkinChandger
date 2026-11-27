#include "TestUtil.h"
#include "backup/BackupManager.h"
#include "core/Database.h"
#include "game/DotaLocator.h"
#include "perf/Benchmark.h"
#include "perf/HardwareInfo.h"
#include "perf/Optimizer.h"
#include "perf/SystemMonitor.h"

#include <QtTest>

using namespace d2cm;

class PerfTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void statistics()
    {
        // 90 frames at 10 ms + 10 frames at 40 ms.
        QVector<double> ft(90, 10.0);
        ft += QVector<double>(10, 40.0);
        const BenchmarkStats s = BenchmarkStats::compute(ft);
        QCOMPARE(s.frames, 100);
        QCOMPARE(s.durationS, 1.3);
        QVERIFY(qAbs(s.avgFps - 100.0 / 1.3) < 1e-9);
        QCOMPARE(s.minFps, 25.0);
        QCOMPARE(s.maxFps, 100.0);
        QCOMPARE(s.p1Low, 25.0);
        QVERIFY(qAbs(s.avgFrameMs - 13.0) < 1e-9);
        QVERIFY(qAbs(s.stdevFrameMs - 9.0) < 1e-9);
        // Invalid samples are ignored; empty input gives zeros.
        QCOMPARE(BenchmarkStats::compute({-1, 0, 1e9}).frames, 0);
        QCOMPARE(Benchmark::deltaPercent(100, 110), 10.0);
    }

    void csvParsing()
    {
        const QByteArray pm =
            "Application,ProcessID,SwapChainAddress,Runtime,MsBetweenPresents,Dropped\n"
            "dota2.exe,1,0x1,DXGI,16.6,0\n"
            "obs64.exe,2,0x2,DXGI,33.3,0\n"
            "dota2.exe,1,0x1,DXGI,\"8.3\",0\n";
        QCOMPARE(Benchmark::parseFrameTimes(pm, QStringLiteral("dota2.exe")), QVector<double>({16.6, 8.3}));
        QCOMPARE(Benchmark::parseFrameTimes(pm).size(), 3);
        QCOMPARE(Benchmark::parseFrameTimes("FrameTime,CPUBusy\n5,1\n6,1\n"), QVector<double>({5, 6}));
        QCOMPARE(Benchmark::parseFrameTimes("1.5\n2.5\n\n3.5\n"), QVector<double>({1.5, 2.5, 3.5}));
        QString err;
        QVERIFY(Benchmark::parseFrameTimes("a,b\n1,2\n", {}, &err).isEmpty());
        QVERIFY(!err.isEmpty());
    }

    void benchmarkHistory()
    {
        QTemporaryDir dir;
        Database db(QStringLiteral("bench-test"));
        QVERIFY(db.open(dir.filePath(QStringLiteral("b.sqlite"))));
        Benchmark b(db);
        QString err;
        QVERIFY(!b.save(QStringLiteral("too short"), {}, QStringLiteral("csv-import"), QVector<double>(10, 16.0), &err));
        QVector<double> ft;
        for (int i = 0; i < 20000; ++i) ft << (i % 100 == 0 ? 50.0 : 10.0);
        auto id = b.save(QStringLiteral("before"), QStringLiteral("Default"), QStringLiteral("csv-import"), ft, &err);
        QVERIFY2(id, qPrintable(err));
        const auto run = b.get(*id);
        QVERIFY(run);
        QCOMPARE(run->stats.frames, 20000);
        QVERIFY(run->samples.size() <= 6000);
        QCOMPARE(*std::max_element(run->samples.begin(), run->samples.end()), 50.0f);   // spikes preserved
        QCOMPARE(b.latest()->id, *id);
        QVERIFY(b.remove(*id));
        QVERIFY(b.history().isEmpty());
        QVERIFY(!b.startCapture(QStringLiteral("/nonexistent/PresentMon.exe"), 10, {}, {}, &err));
    }

    void optimizerTextOps()
    {
        const OptimizerProfile* p = Optimizer::profile(QStringLiteral("max_fps"));
        QVERIFY(p);
        QCOMPARE(Optimizer::profiles().size(), 5);
        for (const auto& prof : Optimizer::profiles()) {
            QVERIFY(!QString::fromLatin1(prof.summary).isEmpty());
            for (const auto& s : prof.settings) QVERIFY(s.why && *s.why);   // every change is explained
        }
        const QString user = QStringLiteral("bind \"F1\" \"say hi\"\nfps_max 120\n");
        const QString once = Optimizer::replaceManagedBlock(user, p->id, p->settings);
        const QString twice = Optimizer::replaceManagedBlock(once, p->id, p->settings);
        QCOMPARE(once, twice);                       // idempotent
        QVERIFY(once.startsWith(user));              // user lines kept
        QCOMPARE(Optimizer::cvarValue(once, QStringLiteral("fps_max")), QStringLiteral("0"));   // managed block wins (last)
        QCOMPARE(Optimizer::stripManagedBlock(once), user);
        QCOMPARE(Optimizer::cvarValue(user, QStringLiteral("fps_max")), QStringLiteral("120"));

        int updated = 0;
        QStringList missing;
        const QString video = QStringLiteral("\"config\"\n{\n\t\"setting.mat_vsync\"\t\t\"1\"\n}\n");
        const QString out = Optimizer::setVideoKeys(video, {{QStringLiteral("setting.mat_vsync"), QStringLiteral("0")},
                                                            {QStringLiteral("setting.unknown"), QStringLiteral("1")}},
                                                    &updated, &missing);
        QCOMPARE(updated, 1);
        QCOMPARE(missing, QStringList{QStringLiteral("setting.unknown")});
        QVERIFY(out.contains(QLatin1String("\"setting.mat_vsync\"\t\t\"0\"")));
        QVERIFY(!out.contains(QLatin1String("setting.unknown")));   // never invents keys
        QCOMPARE(Optimizer::launchOptionsFor(*p), QStringLiteral("-novid -high -map dota"));
    }

    void optimizerApplyAndRestore()
    {
        QTemporaryDir dir;
        const QString installDir = testutil::makeFakeInstall(dir.path());
        const DotaInstall install = DotaLocator::locate(installDir);
        QVERIFY(install.found);
        Database db(QStringLiteral("opt-test"));
        QVERIFY(db.open(dir.filePath(QStringLiteral("o.sqlite"))));
        BackupManager bm(db, dir.filePath(QStringLiteral("backups")));
        Optimizer o(install);
        const OptimizerProfile* p = Optimizer::profile(QStringLiteral("competitive"));

        // Refuses while the game is running.
        ApplyResult r = o.apply(*p, bm, true);
        QVERIFY(!r.ok);
        QVERIFY(!QFile::exists(o.autoexecPath()));

        const QByteArray videoBefore = FileUtil::readFile(o.videoPath());
        const QSize res(1600, 900);
        r = o.apply(*p, bm, false, &res);
        QVERIFY2(r.ok, qPrintable(r.error));
        QVERIFY(r.backupId);
        const QString autoexec = QString::fromUtf8(FileUtil::readFile(o.autoexecPath()));
        QVERIFY(autoexec.contains(QLatin1String("fps_max \"0\"")));
        const QString video = QString::fromUtf8(FileUtil::readFile(o.videoPath()));
        QVERIFY(video.contains(QLatin1String("\"setting.mat_vsync\"\t\t\"0\"")));
        QVERIFY(video.contains(QLatin1String("\"setting.defaultres\"\t\t\"1600\"")));
        QVERIFY(r.skipped >= 1);   // setting.fullscreen is not in the fake video.txt

        // Preview shows current values
        bool sawFps = false;
        for (const SettingChange& c : o.preview(*p))
            if (c.setting.key == QLatin1String("fps_max")) { sawFps = true; QCOMPARE(c.current, QStringLiteral("0")); }
        QVERIFY(sawFps);

        QString err;
        QVERIFY2(o.restoreLastBackup(bm, &err), qPrintable(err));
        QCOMPARE(FileUtil::readFile(o.videoPath()), videoBefore);
        QVERIFY(!QFile::exists(o.autoexecPath()));   // did not exist before applying

        // Remove block keeps user content
        testutil::write(o.autoexecPath(), "echo mine\n");
        QVERIFY(o.apply(*p, bm, false).ok);
        QVERIFY(o.removeManagedBlock(bm, &err));
        QCOMPARE(FileUtil::readFile(o.autoexecPath()), QByteArray("echo mine\n"));
    }

    void hardwareAndMonitor()
    {
        const HardwareInfo h = HardwareInfo::detect(false);
        QVERIFY(h.cpuCores > 0);
        QVERIFY(!h.cpuName.isEmpty());
        QVERIFY(!h.osName.isEmpty());
        SystemMonitor m;
        m.sample();
        QTest::qWait(150);
        const SystemSample s = m.sample();
        QVERIFY(s.memTotalMB > 0);
        QVERIFY(s.cpuPercent >= 0 && s.cpuPercent <= 100);
        QVERIFY(!SystemMonitor::processes().isEmpty());
    }
};

QObject* makePerfTests() { return new PerfTests; }
#include "tst_perf.moc"
