#include "TestEpub.h"
#include "epub/EpubBook.h"
#include "epub/TextExtractor.h"

#include <QTemporaryDir>
#include <QTest>

using namespace yomu;
using yomu::test::EpubBuilder;
using yomu::test::ZipWriter;

class TestEpubBook : public QObject
{
    Q_OBJECT
private:
    static EpubBuilder threeChapters()
    {
        EpubBuilder b;
        b.title(QStringLiteral("Truyện Kiều")).author(QStringLiteral("Nguyễn Du")).language(QStringLiteral("vi"));
        b.chapter(QStringLiteral("Mở đầu"), QStringLiteral("<p>Trăm năm trong cõi người ta</p>"));
        b.chapter(QStringLiteral("Chương 2"), QStringLiteral("<p>Chữ tài chữ mệnh khéo là ghét nhau</p>"));
        b.chapter(QStringLiteral("Chương 3"), QStringLiteral("<p>Trải qua một cuộc bể dâu</p>"));
        return b;
    }

private Q_SLOTS:
    void parsesMetadataAndSpine()
    {
        EpubBook book;
        QVERIFY2(book.openData(threeChapters().build()), qPrintable(book.errorString()));
        QVERIFY(book.isOpen());
        QCOMPARE(book.metadata().title, QStringLiteral("Truyện Kiều"));
        QCOMPARE(book.metadata().authors, QStringList{QStringLiteral("Nguyễn Du")});
        QCOMPARE(book.metadata().language, QStringLiteral("vi"));
        QCOMPARE(book.metadata().identifier, QStringLiteral("urn:uuid:1234"));
        QCOMPARE(book.opfPath(), QStringLiteral("OEBPS/content.opf"));
        QCOMPARE(book.spine().size(), qsizetype(3));
        QCOMPARE(book.spine().at(1).path, QStringLiteral("OEBPS/text/ch2.xhtml"));
        QCOMPARE(book.spineIndexOf(QStringLiteral("OEBPS/text/ch3.xhtml")), 2);
        QCOMPARE(book.spineIndexOf(QStringLiteral("OEBPS/text/ch3.xhtml#frag")), 2);
        QCOMPARE(book.spineIndexOf(QStringLiteral("nope.xhtml")), -1);
        QCOMPARE(book.mediaType(QStringLiteral("OEBPS/text/ch1.xhtml")), QStringLiteral("application/xhtml+xml"));
        QVERIFY(book.readFile(QStringLiteral("OEBPS/text/ch1.xhtml")).has_value());
    }

    void opensFromFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("book.epub"));
        QVERIFY(threeChapters().writeTo(path));
        EpubBook book;
        QVERIFY(book.open(path));
        QCOMPARE(book.filePath(), path);
    }

    void navToc()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().toc(EpubBuilder::TocKind::Nav).build()));
        QCOMPARE(book.toc().size(), qsizetype(3));
        QCOMPARE(book.toc().at(0).title, QStringLiteral("Mở đầu"));
        QCOMPARE(book.toc().at(2).spineIndex, 2);
        QCOMPARE(book.chapterTitle(1), QStringLiteral("Chương 2"));
    }

    void ncxToc()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().toc(EpubBuilder::TocKind::Ncx).build()));
        QCOMPARE(book.toc().size(), qsizetype(3));
        QCOMPARE(book.toc().at(1).title, QStringLiteral("Chương 2"));
        QCOMPARE(book.toc().at(1).path, QStringLiteral("OEBPS/text/ch2.xhtml"));
        QCOMPARE(book.toc().at(1).spineIndex, 1);
    }

    void fallbackTocWhenNone()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().toc(EpubBuilder::TocKind::None).build()));
        QCOMPARE(book.toc().size(), qsizetype(3));
        QCOMPARE(book.toc().at(0).title, QStringLiteral("ch1"));
        QCOMPARE(book.toc().at(0).spineIndex, 0);
    }

    void nestedNavWithFragmentsAndHeadings()
    {
        const QString nav = QStringLiteral(
            "<nav epub:type='landmarks'><ol><li><a href='text/ch2.xhtml'>Landmark</a></li></ol></nav>"
            "<nav epub:type='toc'><ol>"
            "<li><span>Part&nbsp;I</span><ol>"
            "<li><a href='text/ch1.xhtml#a'>One <em>emph</em></a><ol><li><a href='text/ch1.xhtml#b'>Sub</a></li></ol></li>"
            "</ol></li>"
            "<li><a href='text/ch2.xhtml'>Two</a></li>"
            "</ol></nav>");
        EpubBuilder b2;
        b2.toc(EpubBuilder::TocKind::None);
        b2.chapter(QStringLiteral("One"), QStringLiteral("<h1 id='a'>One</h1><h2 id='b'>Sub</h2>"));
        b2.chapter(QStringLiteral("Two"), QStringLiteral("<p>two</p>"));
        b2.extraFile(QStringLiteral("toc.xhtml"), test::xhtmlDocument(QStringLiteral("toc"), nav),
                     QStringLiteral("application/xhtml+xml\" properties=\"nav"));
        EpubBook book;
        QVERIFY2(book.openData(b2.build()), qPrintable(book.errorString()));
        const auto &toc = book.toc();
        QCOMPARE(toc.size(), qsizetype(4));
        QCOMPARE(toc.at(0).title, QStringLiteral("Part I")); // nbsp simplified to space
        QCOMPARE(toc.at(0).depth, 0);
        QCOMPARE(toc.at(0).spineIndex, 0); // inherited from the next entry
        QCOMPARE(toc.at(1).title, QStringLiteral("One emph"));
        QCOMPARE(toc.at(1).depth, 1);
        QCOMPARE(toc.at(1).fragment, QStringLiteral("a"));
        QCOMPARE(toc.at(2).depth, 2);
        QCOMPARE(toc.at(2).fragment, QStringLiteral("b"));
        QCOMPARE(toc.at(3).title, QStringLiteral("Two"));
        QCOMPARE(toc.at(3).depth, 0);
        QCOMPARE(toc.at(3).spineIndex, 1);
    }

    void coverEpub3()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().cover(EpubBuilder::tinyPng()).build()));
        QCOMPARE(book.metadata().coverPath, QStringLiteral("OEBPS/images/front.png"));
        QCOMPARE(book.coverImage().value(), EpubBuilder::tinyPng());
    }

    void coverEpub2Meta()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().cover(EpubBuilder::tinyPng(), true).build()));
        QCOMPARE(book.metadata().coverPath, QStringLiteral("OEBPS/images/front.png"));
    }

    void coverHeuristicByName()
    {
        EpubBuilder b = threeChapters();
        b.extraFile(QStringLiteral("img/my-cover.jpg"), "jpg", QStringLiteral("image/jpeg"));
        EpubBook book;
        QVERIFY(book.openData(b.build()));
        QCOMPARE(book.metadata().coverPath, QStringLiteral("OEBPS/img/my-cover.jpg"));
    }

    void noCover()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().build()));
        QVERIFY(book.metadata().coverPath.isEmpty());
        QVERIFY(!book.coverImage());
    }

    void opfAtRoot()
    {
        EpubBook book;
        QVERIFY(book.openData(threeChapters().opfDir(QString()).build()));
        QCOMPARE(book.opfPath(), QStringLiteral("content.opf"));
        QCOMPARE(book.spine().at(0).path, QStringLiteral("text/ch1.xhtml"));
    }

    void brokenContainerFallsBackToOpfScan()
    {
        // Build a valid book, then replace container.xml with garbage.
        EpubBook reference;
        QVERIFY(reference.openData(threeChapters().build()));
        ZipWriter w;
        w.add(QStringLiteral("mimetype"), "application/epub+zip", false);
        w.add(QStringLiteral("META-INF/container.xml"), "<container><rootfiles><rootfile full-path='wrong.opf'/>");
        for (const auto &s : reference.spine())
            w.add(s.path, reference.readFile(s.path).value());
        w.add(QStringLiteral("OEBPS/content.opf"), reference.readFile(QStringLiteral("OEBPS/content.opf")).value());
        EpubBook book;
        QVERIFY2(book.openData(w.finish()), qPrintable(book.errorString()));
        QCOMPARE(book.spine().size(), qsizetype(3));
    }

    void titleFallsBackToFileName()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("My Novel.epub"));
        QVERIFY(threeChapters().title(QString()).writeTo(path));
        EpubBook book;
        QVERIFY(book.open(path));
        QCOMPARE(book.metadata().title, QStringLiteral("My Novel"));
    }

    void rejectsNonEpub_data()
    {
        QTest::addColumn<QByteArray>("data");
        ZipWriter noOpf;
        noOpf.add(QStringLiteral("hello.txt"), "hi");
        QTest::newRow("no opf") << noOpf.finish();
        QTest::newRow("not zip") << QByteArray("not a zip file at all, really not");
        ZipWriter emptySpine;
        emptySpine.add(QStringLiteral("content.opf"),
                       "<package xmlns='http://www.idpf.org/2007/opf'><metadata/><manifest/><spine/></package>");
        QTest::newRow("empty spine") << emptySpine.finish();
    }
    void rejectsNonEpub()
    {
        QFETCH(QByteArray, data);
        EpubBook book;
        QVERIFY(!book.openData(data));
        QVERIFY(!book.isOpen());
        QVERIFY(!book.errorString().isEmpty());
    }

    void chapterLengthsAndFractions()
    {
        EpubBuilder b;
        b.chapter(QStringLiteral("A"), QStringLiteral("<p>%1</p>").arg(QString(100, QLatin1Char('a'))));
        b.chapter(QStringLiteral("B"), QStringLiteral("<p>%1</p>").arg(QString(300, QLatin1Char('b'))));
        EpubBook book;
        QVERIFY(book.openData(b.build()));
        QCOMPARE(book.chapterLengths(), QList<int>({100, 300}));
        QCOMPARE(book.fractionFor(0, 0), 0.0);
        QCOMPARE(book.fractionFor(0, 50), 50.0 / 400.0);
        QCOMPARE(book.fractionFor(1, 0), 100.0 / 400.0);
        QCOMPARE(book.fractionFor(1, 300), 1.0);
        QCOMPARE(book.fractionFor(1, 99999), 1.0); // clamped
        QCOMPARE(book.fractionFor(-3, 0), 0.0);    // clamped spine
        QCOMPARE(book.positionFor(0.0), qMakePair(0, 0));
        QCOMPARE(book.positionFor(0.5), qMakePair(1, 100));
        QCOMPARE(book.positionFor(1.0), qMakePair(1, 300));
        QCOMPARE(book.positionFor(0.1), qMakePair(0, 40));
        // Round trip
        for (double f : {0.0, 0.123, 0.25, 0.6, 0.99}) {
            const auto [spine, off] = book.positionFor(f);
            QVERIFY(qAbs(book.fractionFor(spine, off) - f) < 0.005);
        }
    }

    void htmlEntitiesInChapters()
    {
        EpubBuilder b;
        b.chapter(QStringLiteral("X"), QStringLiteral("<p>a&nbsp;b&hellip;</p>"));
        EpubBook book;
        QVERIFY(book.openData(b.build()));
        QCOMPARE(book.chapterLengths(), QList<int>({4}));
    }
};

QTEST_MAIN(TestEpubBook)
#include "tst_epubbook.moc"
