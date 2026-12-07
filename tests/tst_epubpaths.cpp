#include "epub/EpubPaths.h"

#include <QTest>

using namespace yomu;

class TestEpubPaths : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void directoryOf()
    {
        QCOMPARE(paths::directoryOf(QStringLiteral("OEBPS/text/ch1.xhtml")), QStringLiteral("OEBPS/text/"));
        QCOMPARE(paths::directoryOf(QStringLiteral("content.opf")), QString());
    }

    void splitFragment()
    {
        auto [p, f] = paths::splitFragment(QStringLiteral("a/b.xhtml#sec-2"));
        QCOMPARE(p, QStringLiteral("a/b.xhtml"));
        QCOMPARE(f, QStringLiteral("sec-2"));
        auto [p2, f2] = paths::splitFragment(QStringLiteral("a/b.xhtml"));
        QCOMPARE(p2, QStringLiteral("a/b.xhtml"));
        QVERIFY(f2.isEmpty());
    }

    void normalize_data()
    {
        QTest::addColumn<QString>("in");
        QTest::addColumn<QString>("out");
        QTest::newRow("plain") << "a/b/c" << "a/b/c";
        QTest::newRow("dot") << "a/./b" << "a/b";
        QTest::newRow("dotdot") << "a/b/../c" << "a/c";
        QTest::newRow("leading slash") << "/a/b" << "a/b";
        QTest::newRow("double slash") << "a//b" << "a/b";
        QTest::newRow("escape root") << "../../a" << "a";
    }
    void normalize()
    {
        QFETCH(QString, in);
        QFETCH(QString, out);
        QCOMPARE(paths::normalize(in), out);
    }

    void resolve_data()
    {
        QTest::addColumn<QString>("base");
        QTest::addColumn<QString>("href");
        QTest::addColumn<QString>("out");
        QTest::newRow("sibling") << "OEBPS/text/ch1.xhtml" << "ch2.xhtml" << "OEBPS/text/ch2.xhtml";
        QTest::newRow("parent") << "OEBPS/text/ch1.xhtml" << "../img/a%20b.png" << "OEBPS/img/a b.png";
        QTest::newRow("fragment kept") << "OEBPS/text/ch1.xhtml" << "ch2.xhtml#p3" << "OEBPS/text/ch2.xhtml#p3";
        QTest::newRow("same doc fragment") << "OEBPS/ch1.xhtml" << "#note1" << "OEBPS/ch1.xhtml#note1";
        QTest::newRow("absolute") << "OEBPS/ch1.xhtml" << "/Images/x.png" << "Images/x.png";
        QTest::newRow("external") << "OEBPS/ch1.xhtml" << "https://example.com/a" << "https://example.com/a";
        QTest::newRow("root opf") << "content.opf" << "text/a.xhtml" << "text/a.xhtml";
        QTest::newRow("unicode") << "OEBPS/c.xhtml" << "Ch%C6%B0%C6%A1ng.xhtml" << QString::fromUtf8("OEBPS/Chương.xhtml");
    }
    void resolve()
    {
        QFETCH(QString, base);
        QFETCH(QString, href);
        QFETCH(QString, out);
        QCOMPARE(paths::resolve(base, href), out);
    }

    void isExternal_data()
    {
        QTest::addColumn<QString>("href");
        QTest::addColumn<bool>("external");
        QTest::newRow("http") << "http://a.com" << true;
        QTest::newRow("https") << "https://a.com/x" << true;
        QTest::newRow("mailto") << "mailto:me@a.com" << true;
        QTest::newRow("relative") << "text/ch1.xhtml" << false;
        QTest::newRow("colon in path") << "dir/a:b.xhtml" << false;
        QTest::newRow("fragment") << "#x" << false;
        QTest::newRow("digit scheme") << "1abc:foo" << false;
    }
    void isExternal()
    {
        QFETCH(QString, href);
        QFETCH(bool, external);
        QCOMPARE(paths::isExternal(href), external);
    }

    void mimeTypes()
    {
        QCOMPARE(paths::mimeTypeForPath(QStringLiteral("a/b.XHTML")), QStringLiteral("application/xhtml+xml"));
        QCOMPARE(paths::mimeTypeForPath(QStringLiteral("x.css")), QStringLiteral("text/css"));
        QCOMPARE(paths::mimeTypeForPath(QStringLiteral("f.woff2")), QStringLiteral("font/woff2"));
        QCOMPARE(paths::mimeTypeForPath(QStringLiteral("c.jpeg")), QStringLiteral("image/jpeg"));
        QCOMPARE(paths::mimeTypeForPath(QStringLiteral("noext")), QStringLiteral("application/octet-stream"));
    }
};

QTEST_GUILESS_MAIN(TestEpubPaths)
#include "tst_epubpaths.moc"
