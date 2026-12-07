#include "TestEpub.h"
#include "util/ZipArchive.h"

#include <QTemporaryDir>
#include <QTest>

using namespace yomu;
using yomu::test::ZipWriter;

class TestZipArchive : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void readsStoredAndDeflatedEntries()
    {
        ZipWriter w;
        w.add(QStringLiteral("a.txt"), "hello", false);
        const QByteArray big(100000, 'x');
        w.add(QStringLiteral("dir/b.txt"), big, true);
        ZipArchive zip;
        QVERIFY2(zip.openData(w.finish()), qPrintable(zip.errorString()));
        QCOMPARE(zip.entries(), QStringList({QStringLiteral("a.txt"), QStringLiteral("dir/b.txt")}));
        QCOMPARE(zip.read(QStringLiteral("a.txt")).value(), QByteArray("hello"));
        QCOMPARE(zip.read(QStringLiteral("dir/b.txt")).value(), big);
        QCOMPARE(zip.uncompressedSize(QStringLiteral("dir/b.txt")), qint64(big.size()));
    }

    void opensFromFile()
    {
        QTemporaryDir dir;
        ZipWriter w;
        w.add(QStringLiteral("x.bin"), QByteArray("\x00\x01\x02", 3));
        const QString path = dir.filePath(QStringLiteral("t.zip"));
        QVERIFY(w.writeTo(path));
        ZipArchive zip;
        QVERIFY(zip.open(path));
        QCOMPARE(zip.read(QStringLiteral("x.bin")).value(), QByteArray("\x00\x01\x02", 3));
        zip.close();
        QVERIFY(!zip.isOpen());
        QVERIFY(!zip.read(QStringLiteral("x.bin")));
    }

    void handlesArchiveComment()
    {
        ZipWriter w;
        w.add(QStringLiteral("f"), "data");
        ZipArchive zip;
        QVERIFY(zip.openData(w.finish(QByteArray(3000, 'c'))));
        QCOMPARE(zip.read(QStringLiteral("f")).value(), QByteArray("data"));
    }

    void caseInsensitiveFallback()
    {
        ZipWriter w;
        w.add(QStringLiteral("OEBPS/Images/Cover.JPG"), "img");
        ZipArchive zip;
        QVERIFY(zip.openData(w.finish()));
        QVERIFY(zip.contains(QStringLiteral("OEBPS/images/cover.jpg")));
        QCOMPARE(zip.resolveName(QStringLiteral("oebps/images/COVER.jpg")).value(), QStringLiteral("OEBPS/Images/Cover.JPG"));
        QCOMPARE(zip.read(QStringLiteral("oebps/images/cover.jpg")).value(), QByteArray("img"));
        QVERIFY(!zip.contains(QStringLiteral("missing")));
        QVERIFY(!zip.read(QStringLiteral("missing")));
    }

    void skipsDirectoriesAndNormalizesNames()
    {
        ZipWriter w;
        w.add(QStringLiteral("folder/"), QByteArray(), false);
        w.add(QStringLiteral("./folder\\file.txt"), "x", false);
        ZipArchive zip;
        QVERIFY(zip.openData(w.finish()));
        QCOMPARE(zip.entries(), QStringList({QStringLiteral("folder/file.txt")}));
    }

    void rejectsGarbage_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("tiny") << QByteArray("PK");
        QTest::newRow("text") << QByteArray(200, 'a');
    }
    void rejectsGarbage()
    {
        QFETCH(QByteArray, data);
        ZipArchive zip;
        QVERIFY(!zip.openData(data));
        QVERIFY(!zip.errorString().isEmpty());
        QVERIFY(!zip.isOpen());
    }

    void missingFileFails()
    {
        ZipArchive zip;
        QVERIFY(!zip.open(QStringLiteral("/nonexistent/file.epub")));
        QVERIFY(!zip.errorString().isEmpty());
    }

    void detectsCorruptData()
    {
        ZipWriter w;
        w.add(QStringLiteral("f.txt"), QByteArray(5000, 'z'), true);
        QByteArray data = w.finish();
        // Flip a byte in the compressed payload (after the 30+5 byte header).
        data[40] = char(data[40] ^ 0x5a);
        ZipArchive zip;
        QVERIFY(zip.openData(data));
        QVERIFY(!zip.read(QStringLiteral("f.txt"))); // CRC or inflate failure
    }

    void truncatedCentralDirectoryFails()
    {
        ZipWriter w;
        w.add(QStringLiteral("f.txt"), "abc");
        QByteArray data = w.finish();
        // Point the central directory offset past the end.
        const int eocd = data.lastIndexOf(QByteArray("PK\x05\x06", 4));
        QVERIFY(eocd > 0);
        data[eocd + 16] = char(0xff);
        data[eocd + 17] = char(0xff);
        ZipArchive zip;
        QVERIFY(!zip.openData(data));
    }
};

QTEST_GUILESS_MAIN(TestZipArchive)
#include "tst_ziparchive.moc"
