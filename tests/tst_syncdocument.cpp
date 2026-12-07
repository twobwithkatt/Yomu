#include "library/Database.h"
#include "sync/SyncDocument.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace yomu;

namespace {

ReadingProgress prog(const QString &key, int spine, qint64 at, double pct = 0.5, const QString &dev = QStringLiteral("a"))
{
    ReadingProgress p;
    p.bookKey = key;
    p.locator = {spine, spine * 10, 0.5};
    p.percent = pct;
    p.updatedAt = at;
    p.device = dev;
    return p;
}

Bookmark bm(const QString &key, const QString &id, qint64 at, bool deleted = false, const QString &label = {})
{
    Bookmark b;
    b.id = id;
    b.bookKey = key;
    b.locator = {1, 2, 0.1};
    b.label = label.isEmpty() ? id : label;
    b.createdAt = 1;
    b.updatedAt = at;
    b.deleted = deleted;
    return b;
}

Highlight hl(const QString &key, const QString &id, qint64 at, const QString &color = QStringLiteral("yellow"))
{
    Highlight h;
    h.id = id;
    h.bookKey = key;
    h.spine = 2;
    h.start = 3;
    h.end = 9;
    h.text = QStringLiteral("text");
    h.color = color;
    h.createdAt = 1;
    h.updatedAt = at;
    return h;
}

} // namespace

class TestSyncDocument : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void jsonRoundTrip()
    {
        SyncDocument doc;
        auto &s = doc.books[QStringLiteral("k1")];
        s.progress = prog(QStringLiteral("k1"), 4, 1234, 0.42, QStringLiteral("desktop"));
        s.bookmarks.insert(QStringLiteral("b"), bm(QStringLiteral("k1"), QStringLiteral("b"), 10));
        s.bookmarks.insert(QStringLiteral("d"), bm(QStringLiteral("k1"), QStringLiteral("d"), 11, true));
        Highlight h = hl(QStringLiteral("k1"), QStringLiteral("h"), 12, QStringLiteral("blue"));
        h.note = QStringLiteral("Ghi chú ✓");
        s.highlights.insert(QStringLiteral("h"), h);
        s.finished = true;
        s.finishedUpdatedAt = 99;
        doc.books[QStringLiteral("k2")].progress = prog(QStringLiteral("k2"), 0, 5);

        const QByteArray json = doc.toJson();
        QString error;
        const auto parsed = SyncDocument::fromJson(json, &error);
        QVERIFY2(parsed, qPrintable(error));
        QCOMPARE(*parsed, doc);
        QCOMPARE(parsed->toJson(), json);
    }

    void largeTimestampsSurvive()
    {
        SyncDocument doc;
        doc.books[QStringLiteral("k")].progress = prog(QStringLiteral("k"), 1, 1765000000123LL);
        const auto parsed = SyncDocument::fromJson(doc.toJson());
        QCOMPARE(parsed->books.value(QStringLiteral("k")).progress->updatedAt, 1765000000123LL);
    }

    void rejectsInvalid_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("garbage") << QByteArray("{nope");
        QTest::newRow("array") << QByteArray("[]");
        QTest::newRow("wrong format") << QByteArray("{\"format\":\"other\",\"version\":1}");
        QTest::newRow("future version") << QByteArray("{\"format\":\"yomu-sync\",\"version\":99,\"books\":{}}");
    }
    void rejectsInvalid()
    {
        QFETCH(QByteArray, json);
        QString error;
        QVERIFY(!SyncDocument::fromJson(json, &error));
        QVERIFY(!error.isEmpty());
    }

    void ignoresItemsWithoutId()
    {
        const QByteArray json = "{\"format\":\"yomu-sync\",\"version\":1,\"books\":{\"k\":{\"bookmarks\":[{\"label\":\"x\"}],"
                                "\"highlights\":[{\"text\":\"y\"}]}}}";
        const auto doc = SyncDocument::fromJson(json);
        QVERIFY(doc);
        QVERIFY(doc->books.value(QStringLiteral("k")).bookmarks.isEmpty());
        QVERIFY(doc->books.value(QStringLiteral("k")).highlights.isEmpty());
    }

    void mergeProgressNewestWins()
    {
        SyncDocument a, b;
        a.books[QStringLiteral("k")].progress = prog(QStringLiteral("k"), 1, 100);
        b.books[QStringLiteral("k")].progress = prog(QStringLiteral("k"), 7, 200);
        QCOMPARE(SyncDocument::merge(a, b).books.value(QStringLiteral("k")).progress->locator.spine, 7);
        QCOMPARE(SyncDocument::merge(b, a).books.value(QStringLiteral("k")).progress->locator.spine, 7);
    }

    void mergeProgressTieBreaksDeterministically()
    {
        SyncDocument a, b;
        a.books[QStringLiteral("k")].progress = prog(QStringLiteral("k"), 1, 100, 0.2, QStringLiteral("x"));
        b.books[QStringLiteral("k")].progress = prog(QStringLiteral("k"), 2, 100, 0.3, QStringLiteral("y"));
        QCOMPARE(SyncDocument::merge(a, b), SyncDocument::merge(b, a));
        QCOMPARE(SyncDocument::merge(a, b).books.value(QStringLiteral("k")).progress->percent, 0.3);
        // Same percent: device name decides.
        b.books[QStringLiteral("k")].progress->percent = 0.2;
        QCOMPARE(SyncDocument::merge(a, b), SyncDocument::merge(b, a));
        QCOMPARE(SyncDocument::merge(a, b).books.value(QStringLiteral("k")).progress->device, QStringLiteral("y"));
    }

    void mergeOneSided()
    {
        SyncDocument a, b;
        a.books[QStringLiteral("only-a")].progress = prog(QStringLiteral("only-a"), 1, 1);
        b.books[QStringLiteral("only-b")].bookmarks.insert(QStringLiteral("x"), bm(QStringLiteral("only-b"), QStringLiteral("x"), 1));
        const auto m = SyncDocument::merge(a, b);
        QCOMPARE(m.books.size(), qsizetype(2));
        QVERIFY(m.books.value(QStringLiteral("only-a")).progress);
        QCOMPARE(m.books.value(QStringLiteral("only-b")).bookmarks.size(), qsizetype(1));
        QCOMPARE(SyncDocument::merge(a, SyncDocument()), a);
    }

    void mergeBookmarksUnionAndTombstones()
    {
        const QString k = QStringLiteral("k");
        SyncDocument a, b;
        a.books[k].bookmarks.insert(QStringLiteral("1"), bm(k, QStringLiteral("1"), 10));
        a.books[k].bookmarks.insert(QStringLiteral("2"), bm(k, QStringLiteral("2"), 10));
        b.books[k].bookmarks.insert(QStringLiteral("2"), bm(k, QStringLiteral("2"), 20, true)); // deleted later on b
        b.books[k].bookmarks.insert(QStringLiteral("3"), bm(k, QStringLiteral("3"), 5));
        const auto m = SyncDocument::merge(a, b);
        const auto &bms = m.books.value(k).bookmarks;
        QCOMPARE(bms.size(), qsizetype(3));
        QVERIFY(!bms.value(QStringLiteral("1")).deleted);
        QVERIFY(bms.value(QStringLiteral("2")).deleted);
        QVERIFY(!bms.value(QStringLiteral("3")).deleted);
        QCOMPARE(m, SyncDocument::merge(b, a));
    }

    void tombstoneWinsTie()
    {
        const QString k = QStringLiteral("k");
        SyncDocument a, b;
        a.books[k].bookmarks.insert(QStringLiteral("1"), bm(k, QStringLiteral("1"), 10));
        b.books[k].bookmarks.insert(QStringLiteral("1"), bm(k, QStringLiteral("1"), 10, true));
        QVERIFY(SyncDocument::merge(a, b).books.value(k).bookmarks.value(QStringLiteral("1")).deleted);
        QVERIFY(SyncDocument::merge(b, a).books.value(k).bookmarks.value(QStringLiteral("1")).deleted);
    }

    void conflictingEditsSameTimestampAreCommutative()
    {
        const QString k = QStringLiteral("k");
        SyncDocument a, b;
        a.books[k].highlights.insert(QStringLiteral("h"), hl(k, QStringLiteral("h"), 10, QStringLiteral("blue")));
        b.books[k].highlights.insert(QStringLiteral("h"), hl(k, QStringLiteral("h"), 10, QStringLiteral("pink")));
        QCOMPARE(SyncDocument::merge(a, b), SyncDocument::merge(b, a));
    }

    void mergeHighlightsNewestEditWins()
    {
        const QString k = QStringLiteral("k");
        SyncDocument a, b;
        a.books[k].highlights.insert(QStringLiteral("h"), hl(k, QStringLiteral("h"), 10, QStringLiteral("blue")));
        b.books[k].highlights.insert(QStringLiteral("h"), hl(k, QStringLiteral("h"), 30, QStringLiteral("pink")));
        QCOMPARE(SyncDocument::merge(a, b).books.value(k).highlights.value(QStringLiteral("h")).color, QStringLiteral("pink"));
    }

    void mergeIsIdempotentAndAssociative()
    {
        const QString k = QStringLiteral("k");
        SyncDocument a, b, c;
        a.books[k].progress = prog(k, 1, 10);
        a.books[k].bookmarks.insert(QStringLiteral("1"), bm(k, QStringLiteral("1"), 1));
        b.books[k].progress = prog(k, 2, 20);
        b.books[k].bookmarks.insert(QStringLiteral("1"), bm(k, QStringLiteral("1"), 5, true));
        c.books[k].highlights.insert(QStringLiteral("h"), hl(k, QStringLiteral("h"), 3));
        c.books[QStringLiteral("z")].finished = true;
        c.books[QStringLiteral("z")].finishedUpdatedAt = 4;
        QCOMPARE(SyncDocument::merge(a, a), a);
        QCOMPARE(SyncDocument::merge(SyncDocument::merge(a, b), c), SyncDocument::merge(a, SyncDocument::merge(b, c)));
    }

    void mergeFinishedFlag()
    {
        const QString k = QStringLiteral("k");
        SyncDocument a, b;
        a.books[k].finished = true;
        a.books[k].finishedUpdatedAt = 10;
        b.books[k].finished = false;
        b.books[k].finishedUpdatedAt = 20;
        QVERIFY(!SyncDocument::merge(a, b).books.value(k).finished);
        b.books[k].finishedUpdatedAt = 10;
        QVERIFY(SyncDocument::merge(a, b).books.value(k).finished);
        QVERIFY(SyncDocument::merge(b, a).books.value(k).finished);
    }

    void purgeTombstones()
    {
        const QString k = QStringLiteral("k");
        SyncDocument d;
        d.books[k].bookmarks.insert(QStringLiteral("old"), bm(k, QStringLiteral("old"), 10, true));
        d.books[k].bookmarks.insert(QStringLiteral("new"), bm(k, QStringLiteral("new"), 500, true));
        d.books[k].bookmarks.insert(QStringLiteral("alive"), bm(k, QStringLiteral("alive"), 1));
        Highlight h = hl(QStringLiteral("e"), QStringLiteral("h"), 1);
        h.deleted = true;
        d.books[QStringLiteral("e")].highlights.insert(QStringLiteral("h"), h);
        d.purgeTombstones(100);
        QCOMPARE(d.books.value(k).bookmarks.keys(), QStringList({QStringLiteral("alive"), QStringLiteral("new")}));
        QVERIFY(!d.books.contains(QStringLiteral("e"))); // empty books removed
    }

    void databaseRoundTrip()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        BookRecord book;
        book.key = QStringLiteral("k");
        book.title = QStringLiteral("T");
        QVERIFY(db.upsertBook(book));
        QVERIFY(db.saveProgress(prog(QStringLiteral("k"), 3, 100)));
        QVERIFY(db.saveBookmark(bm(QStringLiteral("k"), QStringLiteral("b1"), 50)));
        QVERIFY(db.saveHighlight(hl(QStringLiteral("k"), QStringLiteral("h1"), 60)));
        QVERIFY(db.setFinished(QStringLiteral("k"), true, 70));

        const SyncDocument snap = snapshotFromDatabase(db);
        QCOMPARE(snap.books.size(), qsizetype(1));
        const auto s = snap.books.value(QStringLiteral("k"));
        QCOMPARE(s.progress->locator.spine, 3);
        QCOMPARE(s.bookmarks.size(), qsizetype(1));
        QCOMPARE(s.highlights.size(), qsizetype(1));
        QVERIFY(s.finished);
        QCOMPARE(s.finishedUpdatedAt, 70);

        // Applying our own snapshot changes nothing.
        QCOMPARE(applyToDatabase(snap, db), 0);
    }

    void applyRemoteChanges()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(db.saveProgress(prog(QStringLiteral("k"), 1, 100)));
        QVERIFY(db.saveBookmark(bm(QStringLiteral("k"), QStringLiteral("b1"), 50)));

        SyncDocument remote;
        auto &s = remote.books[QStringLiteral("k")];
        s.progress = prog(QStringLiteral("k"), 9, 200);                          // newer -> applied
        s.bookmarks.insert(QStringLiteral("b1"), bm(QStringLiteral("k"), QStringLiteral("b1"), 80, true)); // deleted remotely
        s.bookmarks.insert(QStringLiteral("b2"), bm(QStringLiteral("k"), QStringLiteral("b2"), 10));       // new
        s.highlights.insert(QStringLiteral("h"), hl(QStringLiteral("k"), QStringLiteral("h"), 5));
        s.finished = true;
        s.finishedUpdatedAt = 300;
        remote.books[QStringLiteral("other")].progress = prog(QStringLiteral("other"), 2, 1); // unknown book still stored

        const SyncDocument merged = SyncDocument::merge(snapshotFromDatabase(db), remote);
        QCOMPARE(applyToDatabase(merged, db), 6);
        QCOMPARE(db.progress(QStringLiteral("k"))->locator.spine, 9);
        QCOMPARE(db.bookmarks(QStringLiteral("k")).size(), qsizetype(1));
        QCOMPARE(db.bookmarks(QStringLiteral("k")).at(0).id, QStringLiteral("b2"));
        QCOMPARE(db.highlights(QStringLiteral("k")).size(), qsizetype(1));
        QCOMPARE(db.finishedChangedAt(QStringLiteral("k")), 300);
        QVERIFY(db.progress(QStringLiteral("other")));
        // Second application is a no-op.
        QCOMPARE(applyToDatabase(merged, db), 0);
        QCOMPARE(snapshotFromDatabase(db).books.value(QStringLiteral("k")), merged.books.value(QStringLiteral("k")));
    }

    void staleRemoteDoesNotOverwrite()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(db.saveProgress(prog(QStringLiteral("k"), 5, 500)));
        QVERIFY(db.saveBookmark(bm(QStringLiteral("k"), QStringLiteral("b"), 500, false, QStringLiteral("local"))));
        SyncDocument remote;
        remote.books[QStringLiteral("k")].progress = prog(QStringLiteral("k"), 1, 100);
        remote.books[QStringLiteral("k")].bookmarks.insert(QStringLiteral("b"),
                                                           bm(QStringLiteral("k"), QStringLiteral("b"), 100, false, QStringLiteral("remote")));
        QCOMPARE(applyToDatabase(remote, db), 0);
        QCOMPARE(db.progress(QStringLiteral("k"))->locator.spine, 5);
        QCOMPARE(db.bookmarks(QStringLiteral("k")).at(0).label, QStringLiteral("local"));
    }
};

QTEST_GUILESS_MAIN(TestSyncDocument)
#include "tst_syncdocument.moc"
