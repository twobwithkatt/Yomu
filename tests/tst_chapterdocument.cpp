#include "TestEpub.h"
#include "reader/ChapterDocument.h"
#include "util/XmlUtil.h"

#include <QTest>

using namespace yomu;

class TestChapterDocument : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void wellFormedServedAsXhtml()
    {
        const QByteArray src = test::xhtmlDocument(QStringLiteral("t"), QStringLiteral("<p>a&nbsp;b</p>"));
        const auto out = prepareChapterDocument(src, QStringLiteral("application/xhtml+xml"), "<meta name=\"x\"/>");
        QCOMPARE(out.mimeType, QByteArray("application/xhtml+xml"));
        QVERIFY(out.data.contains("<meta name=\"x\"/></head>"));
        QVERIFY(out.data.contains("a&#160;b"));
        QVERIFY(xml::isWellFormed(out.data));
    }

    void malformedFallsBackToHtml()
    {
        const QByteArray src = "<html><head></head><body><p>open<br></body></html>";
        const auto out = prepareChapterDocument(src, QStringLiteral("application/xhtml+xml"), "<i/>");
        QCOMPARE(out.mimeType, QByteArray("text/html"));
        QCOMPARE(out.data, QByteArray("<html><head><i/></head><body><p>open<br></body></html>"));
    }

    void declaredHtmlStaysHtml()
    {
        const auto out = prepareChapterDocument("<html><head></head><body/></html>", QStringLiteral("text/html"), "X");
        QCOMPARE(out.mimeType, QByteArray("text/html"));
    }

    void stripsBookScripts_data()
    {
        QTest::addColumn<QByteArray>("in");
        QTest::addColumn<QByteArray>("out");
        QTest::newRow("paired") << QByteArray("<p>a</p><script type=\"text/javascript\">alert(1)</script><p>b</p>")
                                << QByteArray("<p>a</p><p>b</p>");
        QTest::newRow("multiline upper") << QByteArray("<SCRIPT>\nx()\n</SCRIPT>ok") << QByteArray("ok");
        QTest::newRow("self closing") << QByteArray("<script src=\"x.js\"/>ok") << QByteArray("ok");
        QTest::newRow("self closing then paired") << QByteArray("<script src=\"a.js\"/><p>keep</p><script>x</script>")
                                                  << QByteArray("<p>keep</p>");
        QTest::newRow("prefixed") << QByteArray("<h:script>x</h:script>ok") << QByteArray("ok");
        QTest::newRow("handlers") << QByteArray("<img src=\"a.png\" onerror=\"evil()\" onload='x'/>")
                                  << QByteArray("<img src=\"a.png\"/>");
        QTest::newRow("handler-like prose kept") << QByteArray("<p>He said once = \"go\"</p>")
                                                 << QByteArray("<p>He said once = \"go\"</p>");
        QTest::newRow("text mentioning script") << QByteArray("<p>a manuscript</p>") << QByteArray("<p>a manuscript</p>");
        QTest::newRow("utf8 kept") << QByteArray("<p>Tiếng Việt</p><script>x</script>")
                                   << QByteArray("<p>Tiếng Việt</p>");
    }
    void stripsBookScripts()
    {
        QFETCH(QByteArray, in);
        QFETCH(QByteArray, out);
        QCOMPARE(stripScripts(in), out);
    }

    void preparedChapterHasNoBookScripts()
    {
        const QByteArray src = test::xhtmlDocument(QStringLiteral("t"), QStringLiteral("<p onclick=\"x()\">hi</p><script>steal()</script>"));
        const auto out = prepareChapterDocument(src, QStringLiteral("application/xhtml+xml"), "<i/>");
        QVERIFY(!out.data.contains("steal"));
        QVERIFY(!out.data.contains("onclick"));
        QCOMPARE(out.mimeType, QByteArray("application/xhtml+xml"));
    }

    void headInjection()
    {
        const QByteArray inj = readerHeadInjection(QStringLiteral("body{color:red}</style><script>x</script>&"),
                                                   QStringLiteral("yomu://app/"));
        QVERIFY(inj.contains("href=\"yomu://app/reader.css\""));
        QVERIFY(inj.contains("src=\"yomu://app/qwebchannel.js\""));
        QVERIFY(inj.contains("src=\"yomu://app/reader.js\""));
        // The user CSS cannot break out of its <style> element.
        QCOMPARE(inj.count("</style>"), 1);
        QVERIFY(!inj.contains("<script>x"));
        // Injected snippet keeps the chapter well-formed.
        const QByteArray doc = test::xhtmlDocument(QStringLiteral("t"), QStringLiteral("<p>x</p>"));
        QVERIFY(xml::isWellFormed(xml::injectIntoHead(doc, inj)));
    }
};

QTEST_GUILESS_MAIN(TestChapterDocument)
#include "tst_chapterdocument.moc"
