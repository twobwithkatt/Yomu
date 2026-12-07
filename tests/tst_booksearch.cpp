#include "TestEpub.h"
#include "epub/BookSearch.h"
#include "epub/EpubBook.h"

#include <QTest>

using namespace yomu;

class TestBookSearch : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void caseAndDiacriticInsensitive()
    {
        const QString text = QStringLiteral("Tiếng Việt là ngôn ngữ. TIẾNG VIỆT đẹp.");
        const auto hits = BookSearch::searchText(text, QStringLiteral("tieng viet"), 3);
        QCOMPARE(hits.size(), qsizetype(2));
        QCOMPARE(hits.at(0).spineIndex, 3);
        QCOMPARE(hits.at(0).start, 0);
        QCOMPARE(hits.at(0).end, 10);
        QCOMPARE(hits.at(0).match, QStringLiteral("Tiếng Việt"));
        QCOMPARE(hits.at(1).match, QStringLiteral("TIẾNG VIỆT"));
        QCOMPARE(text.mid(hits.at(1).start, hits.at(1).end - hits.at(1).start), QStringLiteral("TIẾNG VIỆT"));
    }

    void accentedQueryMatchesPlain()
    {
        const auto hits = BookSearch::searchText(QStringLiteral("cafe and café"), QStringLiteral("CAFÉ"), 0);
        QCOMPARE(hits.size(), qsizetype(2));
    }

    void decomposedTextOffsets()
    {
        // "Việt" uses combining marks: offsets must cover them.
        const QString text = QStringLiteral("xx Việt yy");
        const auto hits = BookSearch::searchText(text, QStringLiteral("viet"), 0);
        QCOMPARE(hits.size(), qsizetype(1));
        QCOMPARE(hits.at(0).start, 3);
        QCOMPARE(hits.at(0).end, 9);
        QCOMPARE(hits.at(0).match, QStringLiteral("Việt"));
    }

    void context()
    {
        const QString text = QStringLiteral("aaaaaaaaaa\nbefore TARGET after\tbbbbbbbbbb");
        const auto hits = BookSearch::searchText(text, QStringLiteral("target"), 0, 10, 7);
        QCOMPARE(hits.size(), qsizetype(1));
        QCOMPARE(hits.at(0).before, QString(QChar(0x2026)) + QStringLiteral("before "));
        QCOMPARE(hits.at(0).after, QStringLiteral(" after") + QChar(0x2026));
        // No artificial space inside a word.
        const auto inner = BookSearch::searchText(QStringLiteral("abcTARGETdef"), QStringLiteral("target"), 0);
        QCOMPARE(inner.at(0).before, QStringLiteral("abc"));
        QCOMPARE(inner.at(0).after, QStringLiteral("def"));
    }

    void limitsAndEmpty()
    {
        const QString text(1000, QLatin1Char('a'));
        QCOMPARE(BookSearch::searchText(text, QStringLiteral("a"), 0, 5).size(), qsizetype(5));
        QVERIFY(BookSearch::searchText(text, QStringLiteral("   "), 0).isEmpty());
        QVERIFY(BookSearch::searchText(QString(), QStringLiteral("a"), 0).isEmpty());
        QVERIFY(BookSearch::searchText(text, QStringLiteral("a"), 0, 0).isEmpty());
        QVERIFY(BookSearch::searchText(text, QStringLiteral("b"), 0).isEmpty());
    }

    void nonOverlapping()
    {
        const auto hits = BookSearch::searchText(QStringLiteral("aaaa"), QStringLiteral("aa"), 0);
        QCOMPARE(hits.size(), qsizetype(2));
        QCOMPARE(hits.at(1).start, 2);
    }

    void wholeBook()
    {
        test::EpubBuilder b;
        b.chapter(QStringLiteral("Một"), QStringLiteral("<p>Con mèo trèo cây cau.</p>"));
        b.chapter(QStringLiteral("Hai"), QStringLiteral("<p>Không có gì.</p>"));
        b.chapter(QStringLiteral("Ba"), QStringLiteral("<p>Hỏi thăm chú <b>mèo</b> đâu.</p><p>Mèo!</p>"));
        EpubBook book;
        QVERIFY(book.openData(b.build()));
        const auto hits = BookSearch::searchBook(book, QStringLiteral("meo"));
        QCOMPARE(hits.size(), qsizetype(3));
        QCOMPARE(hits.at(0).spineIndex, 0);
        QCOMPARE(hits.at(0).chapterTitle, QStringLiteral("Một"));
        QCOMPARE(hits.at(1).spineIndex, 2);
        QCOMPARE(hits.at(2).spineIndex, 2);
        QCOMPARE(hits.at(2).match, QStringLiteral("Mèo"));
        QCOMPARE(BookSearch::searchBook(book, QStringLiteral("meo"), 2).size(), qsizetype(2));
    }
};

QTEST_MAIN(TestBookSearch)
#include "tst_booksearch.moc"
