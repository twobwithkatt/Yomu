#include "TestEpub.h"
#include "epub/TextExtractor.h"

#include <QTest>

using namespace yomu;

class TestTextExtractor : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void extractsBodyTextVerbatim()
    {
        const QByteArray doc = test::xhtmlDocument(QStringLiteral("Title"),
                                                   QStringLiteral("<h1>Ch 1</h1>\n<p>Hello <em>world</em>.</p>"));
        QCOMPARE(text::visibleText(doc), QStringLiteral("Ch 1\nHello world."));
    }

    void skipsScriptStyleAndHead()
    {
        const QByteArray doc = "<html xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>T</title></head>"
                               "<body><style>p{}</style><p>A</p><script>var x=1;</script><p>B</p></body></html>";
        QCOMPARE(text::visibleText(doc), QStringLiteral("AB"));
    }

    void decodesEntitiesLikeBrowser()
    {
        const QByteArray doc = "<html><body><p>a&nbsp;b &amp; c &#8212; d</p></body></html>";
        QCOMPARE(text::visibleText(doc), QStringLiteral("a b & c — d"));
    }

    void includesCdata()
    {
        const QByteArray doc = "<html><body><p><![CDATA[x < y]]></p></body></html>";
        QCOMPARE(text::visibleText(doc), QStringLiteral("x < y"));
    }

    void lenientFallbackForBrokenMarkup()
    {
        const QByteArray doc = "<html><body><p>One<br>Two <b>three</p><script>bad()</script></body></html>";
        const QString t = text::visibleText(doc);
        QCOMPARE(t, QStringLiteral("OneTwo three"));
    }

    void noBodyUsesLenient()
    {
        QCOMPARE(text::visibleText("<div>just a fragment</div>"), QStringLiteral("just a fragment"));
    }

    void lengthMatchesUtf16()
    {
        // Emoji take two UTF-16 units, like JavaScript string length.
        const QByteArray doc = QStringLiteral("<html><body><p>a😀b</p></body></html>").toUtf8();
        QCOMPARE(text::visibleText(doc).size(), qsizetype(4));
    }

    void fold_data()
    {
        QTest::addColumn<QString>("in");
        QTest::addColumn<QString>("out");
        QTest::newRow("ascii") << "Hello" << "hello";
        QTest::newRow("vietnamese") << QStringLiteral("Tiếng Việt") << "tieng viet";
        QTest::newRow("d stroke") << QStringLiteral("Đường đi") << "duong di";
        QTest::newRow("french") << QStringLiteral("Éléphant Çà") << "elephant ca";
        QTest::newRow("decomposed input") << QStringLiteral("é") << "e";
    }
    void fold()
    {
        QFETCH(QString, in);
        QFETCH(QString, out);
        QCOMPARE(text::fold(in), out);
    }

    void foldMapPointsToSource()
    {
        QList<int> map;
        const QString src = QStringLiteral("Aé́b");
        const QString folded = text::fold(src, &map);
        QCOMPARE(folded, QStringLiteral("aeb"));
        QCOMPARE(map, QList<int>({0, 1, 3}));
    }

    void stripTags()
    {
        QCOMPARE(text::stripTags(QStringLiteral("<p>Hello <b>there</b></p>")), QStringLiteral("Hello there"));
        QCOMPARE(text::stripTags(QStringLiteral("  plain  ")), QStringLiteral("plain"));
        QCOMPARE(text::stripTags(QStringLiteral("a &amp; b")), QStringLiteral("a & b"));
    }
};

QTEST_MAIN(TestTextExtractor)
#include "tst_textextractor.moc"
