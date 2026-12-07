#include "reader/ReaderStyle.h"

#include <QTest>

using namespace yomu;

class TestReaderStyle : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void themes()
    {
        const auto themes = builtInThemes();
        QVERIFY(themes.size() >= 6);
        QStringList ids;
        for (const auto &t : themes) {
            QVERIFY(!ids.contains(t.id));
            ids << t.id;
            QVERIFY(t.background.isValid());
            QVERIFY(t.foreground.isValid());
            // Dark themes have dark backgrounds and vice versa.
            QCOMPARE(t.dark, t.background.lightnessF() < 0.5);
            // Readable contrast between text and page.
            QVERIFY2(qAbs(t.background.lightnessF() - t.foreground.lightnessF()) > 0.45, qPrintable(t.id));
        }
        QVERIFY(themeById(QStringLiteral("night")));
        QVERIFY(themeById(QStringLiteral("night"))->dark);
        QVERIFY(!themeById(QStringLiteral("nope")));
        QCOMPARE(themes.first().id, QStringLiteral("original"));
    }

    void clamping()
    {
        ReaderStyle s;
        s.fontSize = 500;
        s.lineHeight = 0.2;
        s.margin = 9;
        s.themeId = QStringLiteral("bogus");
        s.fontFamily = QStringLiteral("  Evil\"; } body { x: y  ");
        s.layout = ReaderStyle::Layout(7);
        const ReaderStyle c = s.clamped();
        QCOMPARE(c.fontSize, ReaderStyle::MaxFontSize);
        QCOMPARE(c.lineHeight, ReaderStyle::MinLineHeight);
        QCOMPARE(c.margin, 2);
        QCOMPARE(c.themeId, QStringLiteral("original"));
        QCOMPARE(c.fontFamily, QStringLiteral("Evil body x: y"));
        QCOMPARE(c.layout, ReaderStyle::Layout::Auto);

        s.fontSize = std::numeric_limits<double>::quiet_NaN();
        QCOMPARE(s.clamped().fontSize, 19.0);
    }

    void jsonRoundTrip()
    {
        ReaderStyle s;
        s.themeId = QStringLiteral("paper");
        s.fontFamily = QStringLiteral("Noto Serif");
        s.fontSize = 22;
        s.lineHeight = 1.8;
        s.margin = 2;
        s.justify = false;
        s.hyphenate = false;
        s.boldText = true;
        s.layout = ReaderStyle::Layout::Double;
        QCOMPARE(ReaderStyle::fromJson(s.toJson()), s);
        QCOMPARE(ReaderStyle::fromJson({}), ReaderStyle());
    }

    void sanitizeFontFamily()
    {
        QCOMPARE(yomu::sanitizeFontFamily(QStringLiteral("Be Vietnam Pro")), QStringLiteral("Be Vietnam Pro"));
        QCOMPARE(yomu::sanitizeFontFamily(QStringLiteral("a'b\"c\\d;e{f}g<h>")), QStringLiteral("abcdefgh"));
        QCOMPARE(yomu::sanitizeFontFamily(QStringLiteral("\"\"")), QString());
    }

    void margins()
    {
        ReaderStyle s;
        s.margin = 0;
        const int narrow = horizontalMargin(s, 1000);
        s.margin = 1;
        const int normal = horizontalMargin(s, 1000);
        s.margin = 2;
        const int wide = horizontalMargin(s, 1000);
        QVERIFY(narrow < normal && normal < wide);
        QVERIFY(horizontalMargin(s, 100) >= 44); // minimum
        QVERIFY(verticalMargin(s, 800) >= 24);
    }

    void columns()
    {
        ReaderStyle s;
        QVERIFY(!useTwoColumns(s, 900, 700));   // too narrow
        QVERIFY(useTwoColumns(s, 1400, 800));   // wide landscape
        QVERIFY(!useTwoColumns(s, 1200, 1200)); // square
        s.layout = ReaderStyle::Layout::Single;
        QVERIFY(!useTwoColumns(s, 2000, 800));
        s.layout = ReaderStyle::Layout::Double;
        QVERIFY(useTwoColumns(s, 800, 1000));
        QVERIFY(!useTwoColumns(s, 500, 1000));
    }

    void largeTextFallsBackToOneColumn()
    {
        ReaderStyle s;
        QVERIFY(useTwoColumns(s, 1860, 1100));
        s.fontSize = 32;
        QVERIFY(!useTwoColumns(s, 1860, 1100)); // each page would be < 30em
        s.fontSize = 44;
        s.layout = ReaderStyle::Layout::Double;
        QVERIFY(useTwoColumns(s, 1860, 1100));  // forced spread allowed down to 12em
        QVERIFY(!useTwoColumns(s, 900, 1100));
    }

    void spreadGapIsModerate()
    {
        // Wide margin on a large screen: the gap stays moderate, the rest goes outside.
        ReaderStyle s;
        s.margin = 2;
        const PageLayout l = pageLayout(s, 1860, 1100);
        QVERIFY(l.twoColumns);
        QCOMPARE(l.marginX * 2, columnGap(1860));
        QVERIFY(columnGap(1860) <= 110);
        QCOMPARE(l.marginX + l.sidePadding, horizontalMargin(s, 1860)); // outer margin preserved
        QVERIFY(buildReaderCss(s, 1860, 1100).contains(QStringLiteral("--yomu-margin-x:%1px").arg(l.marginX)));
        QCOMPARE(columnGap(400), 48);
        QCOMPARE(columnGap(5000), 110);
    }

    void singleColumnLineLengthIsCapped()
    {
        ReaderStyle s;
        s.layout = ReaderStyle::Layout::Single;
        const PageLayout wide = pageLayout(s, 1860, 1100);
        QVERIFY(!wide.twoColumns);
        const int column = 1860 - 2 * wide.sidePadding - 2 * wide.marginX;
        QVERIFY(qAbs(column - int(s.fontSize * 40)) <= 1);
        const PageLayout narrow = pageLayout(s, 700, 900);
        QCOMPARE(narrow.sidePadding, 0);
        QCOMPARE(narrow.marginX, horizontalMargin(s, 700));
    }

    void cssOriginalTheme()
    {
        ReaderStyle s;
        const QString css = buildReaderCss(s, 1000, 800);
        QVERIFY(css.contains(QStringLiteral("font-size:19px !important")));
        QVERIFY(css.contains(QStringLiteral("--yomu-columns:1")));
        QVERIFY(css.contains(QStringLiteral("--yomu-bg:#ffffff")));
        QVERIFY(css.contains(QStringLiteral("text-align:justify")));
        QVERIFY(css.contains(QStringLiteral("hyphens:auto")));
        QVERIFY(!css.contains(QStringLiteral("font-family"))); // publisher font
        QVERIFY(!css.contains(QStringLiteral("color:inherit"))); // book colors kept
        QVERIFY(css.contains(QStringLiteral("color-scheme:light")));
        QVERIFY(!css.contains(QLatin1Char('<')));
    }

    void cssCustomized()
    {
        ReaderStyle s;
        s.themeId = QStringLiteral("night");
        s.fontFamily = QStringLiteral("Literata");
        s.fontSize = 20.5;
        s.lineHeight = 1.7;
        s.justify = false;
        s.hyphenate = false;
        s.boldText = true;
        const QString css = buildReaderCss(s, 1600, 900);
        QVERIFY(css.contains(QStringLiteral("font-family:\"Literata\" !important")));
        QVERIFY(css.contains(QStringLiteral("font-size:20.5px !important")));
        QVERIFY(css.contains(QStringLiteral("line-height:1.7 !important")));
        QVERIFY(css.contains(QStringLiteral("--yomu-columns:2")));
        QVERIFY(css.contains(QStringLiteral("color:#e3e3e8 !important")));
        QVERIFY(css.contains(QStringLiteral("color:inherit !important")));
        QVERIFY(css.contains(QStringLiteral("text-align:start")));
        QVERIFY(css.contains(QStringLiteral("hyphens:manual")));
        QVERIFY(css.contains(QStringLiteral("font-weight:600")));
        QVERIFY(css.contains(QStringLiteral("color-scheme:dark")));
        QVERIFY(css.contains(QStringLiteral("filter:brightness")));
        QVERIFY(css.contains(QStringLiteral(":not(pre)")));
    }
};

QTEST_GUILESS_MAIN(TestReaderStyle)
#include "tst_readerstyle.moc"
