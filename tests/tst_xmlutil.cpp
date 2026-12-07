#include "util/XmlUtil.h"

#include <QTest>

using namespace yomu;

class TestXmlUtil : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void sanitizeEntities_data()
    {
        QTest::addColumn<QByteArray>("in");
        QTest::addColumn<QByteArray>("out");
        QTest::newRow("no entities") << QByteArray("<p>hi</p>") << QByteArray("<p>hi</p>");
        QTest::newRow("xml builtins kept") << QByteArray("a &amp; b &lt; &gt; &quot; &apos;")
                                           << QByteArray("a &amp; b &lt; &gt; &quot; &apos;");
        QTest::newRow("nbsp") << QByteArray("a&nbsp;b") << QByteArray("a&#160;b");
        QTest::newRow("mdash") << QByteArray("&mdash;") << QByteArray("&#8212;");
        QTest::newRow("numeric kept") << QByteArray("&#8212; &#x2014;") << QByteArray("&#8212; &#x2014;");
        QTest::newRow("stray ampersand") << QByteArray("Tom & Jerry") << QByteArray("Tom &amp; Jerry");
        QTest::newRow("unknown entity") << QByteArray("&bogus;") << QByteArray("&amp;bogus;");
        QTest::newRow("unterminated") << QByteArray("&nbsp x") << QByteArray("&amp;nbsp x");
        QTest::newRow("at end") << QByteArray("x&") << QByteArray("x&amp;");
    }
    void sanitizeEntities()
    {
        QFETCH(QByteArray, in);
        QFETCH(QByteArray, out);
        QCOMPARE(xml::sanitizeEntities(in), out);
    }

    void sanitizedIsWellFormed()
    {
        const QByteArray doc = "<html><body><p>A&nbsp;B &hellip; &copy; R&D</p></body></html>";
        QVERIFY(!xml::isWellFormed(doc));
        QVERIFY(xml::isWellFormed(xml::sanitizeEntities(doc)));
    }

    void isWellFormed()
    {
        QVERIFY(xml::isWellFormed("<a><b/></a>"));
        QVERIFY(!xml::isWellFormed("<a><b></a>"));
        QVERIFY(!xml::isWellFormed("<p>unclosed"));
    }

    void injectIntoHead_data()
    {
        QTest::addColumn<QByteArray>("doc");
        QTest::addColumn<QByteArray>("expected");
        QTest::newRow("head") << QByteArray("<html><head><title>t</title></head><body/></html>")
                              << QByteArray("<html><head><title>t</title>X</head><body/></html>");
        QTest::newRow("uppercase head") << QByteArray("<HTML><HEAD></HEAD></HTML>") << QByteArray("<HTML><HEAD>X</HEAD></HTML>");
        QTest::newRow("prefixed head") << QByteArray("<h:html><h:head></h:head></h:html>")
                                       << QByteArray("<h:html><h:head>X</h:head></h:html>");
        QTest::newRow("empty head") << QByteArray("<html><head/><body/></html>")
                                    << QByteArray("<html><head>X</head><body/></html>");
        QTest::newRow("no head") << QByteArray("<html xmlns=\"x\"><body/></html>")
                                 << QByteArray("<html xmlns=\"x\"><head>X</head><body/></html>");
        QTest::newRow("fragment") << QByteArray("<p>hi</p>") << QByteArray("X<p>hi</p>");
        QTest::newRow("header element not head") << QByteArray("<html><body><header/></body></html>")
                                                 << QByteArray("<html><head>X</head><body><header/></body></html>");
    }
    void injectIntoHead()
    {
        QFETCH(QByteArray, doc);
        QFETCH(QByteArray, expected);
        QCOMPARE(xml::injectIntoHead(doc, "X"), expected);
    }

    void injectPreservesUtf8()
    {
        const QByteArray doc = QStringLiteral("<html><head><title>Tiếng Việt</title></head></html>").toUtf8();
        const QByteArray out = xml::injectIntoHead(doc, "<s/>");
        QCOMPARE(QString::fromUtf8(out), QStringLiteral("<html><head><title>Tiếng Việt</title><s/></head></html>"));
    }

    void escape() { QCOMPARE(xml::escape(QStringLiteral("a<b>&\"")), QStringLiteral("a&lt;b&gt;&amp;&quot;")); }
};

QTEST_GUILESS_MAIN(TestXmlUtil)
#include "tst_xmlutil.moc"
