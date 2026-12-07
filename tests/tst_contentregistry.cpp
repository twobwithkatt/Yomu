#include "TestEpub.h"
#include "epub/EpubBook.h"
#include "reader/ContentRegistry.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace yomu;

class TestContentRegistry : public QObject
{
    Q_OBJECT
private:
    std::shared_ptr<EpubBook> m_book;
    QTemporaryDir m_assets;

private Q_SLOTS:
    void initTestCase()
    {
        test::EpubBuilder b;
        b.chapter(QStringLiteral("One"), QStringLiteral("<p>Hello <img src=\"../images/front.png\"/></p><script>bad()</script>"));
        b.cover(test::EpubBuilder::tinyPng());
        b.extraFile(QStringLiteral("text/Note Page.xhtml"),
                    test::xhtmlDocument(QStringLiteral("n"), QStringLiteral("<p onclick=\"x()\">note</p>")),
                    QStringLiteral("application/xhtml+xml"));
        m_book = std::make_shared<EpubBook>();
        QVERIFY(m_book->openData(b.build()));
        ContentRegistry::instance().registerBook(QStringLiteral("k1"), m_book);

        QFile css(m_assets.filePath(QStringLiteral("reader.css")));
        QVERIFY(css.open(QIODevice::WriteOnly));
        css.write("html{}");
        css.close();
        ContentRegistry::instance().setAssetDir(m_assets.path());
    }

    void urlRoundTrip_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("fragment");
        QTest::newRow("simple") << "OEBPS/text/ch1.xhtml" << "";
        QTest::newRow("spaces") << "OEBPS/text/Note Page.xhtml" << "sec 1";
        QTest::newRow("unicode") << QStringLiteral("OEBPS/Chương 1.xhtml") << QStringLiteral("đoạn");
        QTest::newRow("percent and hash chars") << "a/100%#b.xhtml" << "";
    }
    void urlRoundTrip()
    {
        QFETCH(QString, path);
        QFETCH(QString, fragment);
        const QUrl url = ContentRegistry::urlFor(QStringLiteral("abc"), path, fragment);
        QCOMPARE(url.scheme(), QStringLiteral("yomu"));
        QCOMPARE(url.host(), QStringLiteral("book"));
        const auto parsed = ContentRegistry::parse(QUrl(url.toString(QUrl::FullyEncoded)));
        QCOMPARE(parsed.bookKey, QStringLiteral("abc"));
        QCOMPARE(parsed.path, path);
        QCOMPARE(parsed.fragment, fragment);
    }

    void parseRejectsForeignUrls()
    {
        QVERIFY(ContentRegistry::parse(QUrl(QStringLiteral("https://book/abc/x"))).bookKey.isEmpty());
        QVERIFY(ContentRegistry::parse(QUrl(QStringLiteral("yomu://other/abc/x"))).bookKey.isEmpty());
        QVERIFY(ContentRegistry::parse(QUrl(QStringLiteral("yomu://book/abc"))).bookKey.isEmpty());
        // Traversal is normalized away.
        QCOMPARE(ContentRegistry::parse(QUrl(QStringLiteral("yomu://book/k/../../etc/passwd"))).path, QStringLiteral("etc/passwd"));
    }

    void servesSpineDocumentWithInjection()
    {
        ContentRegistry::instance().setUserCss(QStringLiteral("body{color:red}"));
        const auto r = ContentRegistry::instance().fetch(ContentRegistry::urlFor(QStringLiteral("k1"), QStringLiteral("OEBPS/text/ch1.xhtml")));
        QCOMPARE(r.status, 200);
        QCOMPARE(r.mimeType, QByteArray("application/xhtml+xml"));
        QVERIFY(r.data.contains("<style id=\"yomu-user-css\" type=\"text/css\">body{color:red}</style>"));
        QVERIFY(r.data.contains("yomu://book/_app/reader.js"));
        QVERIFY(!r.data.contains("bad()"));
    }

    void servesResourcesRaw()
    {
        const auto r = ContentRegistry::instance().fetch(ContentRegistry::urlFor(QStringLiteral("k1"), QStringLiteral("OEBPS/images/front.png")));
        QCOMPARE(r.status, 200);
        QCOMPARE(r.mimeType, QByteArray("image/png"));
        QCOMPARE(r.data, test::EpubBuilder::tinyPng());
    }

    void nonSpineHtmlHasScriptsStripped()
    {
        const auto r = ContentRegistry::instance().fetch(ContentRegistry::urlFor(QStringLiteral("k1"), QStringLiteral("OEBPS/text/Note Page.xhtml")));
        QCOMPARE(r.status, 200);
        QVERIFY(r.data.contains("note"));
        QVERIFY(!r.data.contains("onclick"));
        QVERIFY(!r.data.contains("yomu-user-css")); // not a reading document
    }

    void errors()
    {
        auto &reg = ContentRegistry::instance();
        QCOMPARE(reg.fetch(ContentRegistry::urlFor(QStringLiteral("k1"), QStringLiteral("missing.xhtml"))).status, 404);
        QCOMPARE(reg.fetch(ContentRegistry::urlFor(QStringLiteral("closed"), QStringLiteral("a.xhtml"))).status, 403);
        QCOMPARE(reg.fetch(QUrl(QStringLiteral("https://example.com/"))).status, 404);
    }

    void assets()
    {
        auto &reg = ContentRegistry::instance();
        const auto css = reg.fetch(QUrl(QStringLiteral("yomu://book/_app/reader.css")));
        QCOMPARE(css.status, 200);
        QCOMPARE(css.data, QByteArray("html{}"));
        QCOMPARE(css.mimeType, QByteArray("text/css"));
        QCOMPARE(reg.fetch(QUrl(QStringLiteral("yomu://book/_app/missing.js"))).status, 404);
        QCOMPARE(reg.fetch(QUrl(QStringLiteral("yomu://book/_app/..%2F..%2Fetc%2Fpasswd"))).status, 404);
        QCOMPARE(reg.fetch(QUrl(QStringLiteral("yomu://book/_app/.hidden"))).status, 404);
    }

    void unregister()
    {
        auto &reg = ContentRegistry::instance();
        QVERIFY(reg.hasBook(QStringLiteral("k1")));
        reg.unregisterBook(QStringLiteral("k1"));
        QVERIFY(!reg.hasBook(QStringLiteral("k1")));
        QCOMPARE(reg.fetch(ContentRegistry::urlFor(QStringLiteral("k1"), QStringLiteral("OEBPS/text/ch1.xhtml"))).status, 403);
    }
};

QTEST_GUILESS_MAIN(TestContentRegistry)
#include "tst_contentregistry.moc"
