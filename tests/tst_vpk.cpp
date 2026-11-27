#include "TestUtil.h"
#include "vpk/Crc32.h"
#include "vpk/VpkArchive.h"
#include "vpk/VpkWriter.h"

#include <QCryptographicHash>
#include <QtTest>

using namespace d2cm;

namespace {
template <typename T>
void put(QByteArray& b, T v)
{
    char tmp[sizeof(T)];
    qToLittleEndian<T>(v, tmp);
    b.append(tmp, sizeof(T));
}
void str(QByteArray& b, const char* s)
{
    b.append(s);
    b.append('\0');
}
} // namespace

class VpkTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void crc32KnownValue() { QCOMPARE(Crc32::of(QByteArray("123456789")), 0xCBF43926u); }

    void writeAndReadBack()
    {
        QTemporaryDir dir;
        VpkWriter w;
        const QByteArray a(1000, 'a'), b = QByteArray("hello"), c;
        w.addFile(QStringLiteral("Models/Heroes/Axe/axe.vmdl_c"), a);
        w.addFile(QStringLiteral("readme"), b);                  // no dir, no extension
        w.addFile(QStringLiteral("particles/a.b.vpcf_c"), b);    // multiple dots
        w.addFile(QStringLiteral("empty.txt"), c);
        const QString path = dir.filePath(QStringLiteral("t.vpk"));
        QString err;
        QVERIFY2(w.write(path, &err), qPrintable(err));

        VpkArchive v;
        QVERIFY2(v.open(path, &err), qPrintable(err));
        QCOMPARE(v.version(), 2u);
        QCOMPARE(v.entries().size(), 4);
        QCOMPARE(v.archiveCount(), 0);
        QVERIFY(!v.hasSignature());
        const VpkEntry* e = v.find(QStringLiteral("models/heroes/axe/axe.vmdl_c"));
        QVERIFY(e);
        QCOMPARE(v.read(*e), a);
        QCOMPARE(v.read(*v.find(QStringLiteral("readme"))), b);
        QCOMPARE(v.read(*v.find(QStringLiteral("particles/a.b.vpcf_c"))), b);
        QCOMPARE(v.read(*v.find(QStringLiteral("empty.txt"))).size(), 0);
        const VpkVerifyReport r = v.verify();
        QVERIFY(r.ok());
        QVERIFY(r.treeMd5Present && r.treeMd5Ok && r.wholeFileMd5Ok);
        QCOMPARE(r.checked, 4);

        QVERIFY2(v.extract(*e, dir.filePath(QStringLiteral("out")), &err), qPrintable(err));
        QCOMPARE(FileUtil::readFile(dir.filePath(QStringLiteral("out/models/heroes/axe/axe.vmdl_c"))), a);
    }

    void detectsCorruption()
    {
        QTemporaryDir dir;
        VpkWriter w;
        w.addFile(QStringLiteral("a/b.txt"), QByteArray(64, 'x'));
        const QString path = dir.filePath(QStringLiteral("c.vpk"));
        QVERIFY(w.write(path));
        QByteArray raw = FileUtil::readFile(path);
        // Flip a byte inside the file data (after header+tree).
        raw[raw.size() - 48 - 10] = 'Y';
        testutil::write(path, raw);
        VpkArchive v;
        QVERIFY(v.open(path));
        const VpkVerifyReport r = v.verify();
        QVERIFY(!r.ok());
        QCOMPARE(r.crcFailures, 1);
        QVERIFY(!r.wholeFileMd5Ok);
        QString err;
        QVERIFY(!v.extract(v.entries().first(), dir.filePath(QStringLiteral("o")), &err));
        QVERIFY(err.contains(QLatin1String("CRC")));
    }

    void rejectsGarbage()
    {
        QTemporaryDir dir;
        testutil::write(dir.filePath(QStringLiteral("x.vpk")), "not a vpk at all");
        VpkArchive v;
        QString err;
        QVERIFY(!v.open(dir.filePath(QStringLiteral("x.vpk")), &err));
        QVERIFY(!err.isEmpty());
        // Valid signature, truncated tree.
        QByteArray b;
        put<quint32>(b, 0x55AA1234u);
        put<quint32>(b, 1);
        put<quint32>(b, 1000);
        testutil::write(dir.filePath(QStringLiteral("y.vpk")), b);
        QVERIFY(!v.open(dir.filePath(QStringLiteral("y.vpk")), &err));
    }

    void multiChunkV1WithPreload()
    {
        // Hand-built pak01_dir.vpk (v1) + pak01_000.vpk with one preloaded entry,
        // matching Valve's layout. Independent of VpkWriter.
        QTemporaryDir dir;
        const QByteArray content0 = "PRELOAD-" + QByteArray("chunk-data-0");   // preload 8 bytes + 12 in chunk
        const QByteArray content1 = "second file";
        QByteArray chunk = QByteArray("chunk-data-0") + content1;
        QByteArray tree;
        str(tree, "txt");
        str(tree, "scripts");
        str(tree, "one");
        put<quint32>(tree, Crc32::of(content0));
        put<quint16>(tree, 8);       // preload
        put<quint16>(tree, 0);       // archive 000
        put<quint32>(tree, 0);
        put<quint32>(tree, 12);
        put<quint16>(tree, 0xFFFF);
        tree.append("PRELOAD-");
        str(tree, "two");
        put<quint32>(tree, Crc32::of(content1));
        put<quint16>(tree, 0);
        put<quint16>(tree, 0);
        put<quint32>(tree, 12);
        put<quint32>(tree, quint32(content1.size()));
        put<quint16>(tree, 0xFFFF);
        tree.append('\0');   // end files
        tree.append('\0');   // end dirs
        tree.append('\0');   // end exts
        QByteArray head;
        put<quint32>(head, 0x55AA1234u);
        put<quint32>(head, 1);
        put<quint32>(head, quint32(tree.size()));
        testutil::write(dir.filePath(QStringLiteral("pak01_dir.vpk")), head + tree);

        VpkArchive v;
        QString err;
        QVERIFY2(v.open(dir.filePath(QStringLiteral("pak01_dir.vpk")), &err), qPrintable(err));
        QCOMPARE(v.archiveCount(), 1);
        QCOMPARE(v.missingArchives(), QStringList{QStringLiteral("pak01_000.vpk")});
        const VpkEntry* one = v.find(QStringLiteral("scripts/one.txt"));
        QVERIFY(one);
        QVERIFY(v.read(*one, &err).isEmpty());
        QVERIFY(err.contains(QLatin1String("000")));

        testutil::write(dir.filePath(QStringLiteral("pak01_000.vpk")), chunk);
        VpkArchive v2;
        QVERIFY(v2.open(dir.filePath(QStringLiteral("pak01_dir.vpk"))));
        QVERIFY(v2.missingArchives().isEmpty());
        QCOMPARE(v2.read(*v2.find(QStringLiteral("scripts/one.txt"))), content0);
        QCOMPARE(v2.read(*v2.find(QStringLiteral("scripts/two.txt"))), content1);
        QVERIFY(v2.verify().ok());
    }

    void extractRefusesTraversal()
    {
        QTemporaryDir dir;
        VpkWriter w;
        w.addFile(QStringLiteral("../../evil.txt"), "x");
        QVERIFY(w.write(dir.filePath(QStringLiteral("e.vpk"))));
        VpkArchive v;
        QVERIFY(v.open(dir.filePath(QStringLiteral("e.vpk"))));
        QString err;
        QVERIFY(!v.extract(v.entries().first(), dir.filePath(QStringLiteral("out")), &err));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("evil.txt"))));
    }

    void verifyCancellation()
    {
        QTemporaryDir dir;
        VpkWriter w;
        for (int i = 0; i < 600; ++i) w.addFile(QStringLiteral("f/%1.bin").arg(i), QByteArray(16, char(i)));
        QVERIFY(w.write(dir.filePath(QStringLiteral("big.vpk"))));
        VpkArchive v;
        QVERIFY(v.open(dir.filePath(QStringLiteral("big.vpk"))));
        std::atomic_bool cancel{false};
        int calls = 0;
        const VpkVerifyReport r = v.verify([&](int, int) { if (++calls == 1) cancel = true; }, &cancel);
        QVERIFY(r.cancelled);
        QVERIFY(!r.ok());
    }
};

QObject* makeVpkTests() { return new VpkTests; }
#include "tst_vpk.moc"
