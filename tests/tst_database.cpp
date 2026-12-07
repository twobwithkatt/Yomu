#include "library/Database.h"

#include <QTemporaryDir>
#include <QTest>

using namespace yomu;

class TestDatabase : public QObject
{
    Q_OBJECT
private:
    static BookRecord sampleBook(const QString &key = QStringLiteral("abc123"))
    {
        BookRecord b;
        b.key = key;
        b.title = QStringLiteral("Dế Mèn phiêu lưu ký");
        b.author = QStringLiteral("Tô Hoài");
        b.language = QStringLiteral("vi");
        b.driveFileId = QStringLiteral("drive-") + key;
        b.driveFileName = QStringLiteral("de-men.epub");
        b.size = 12345;
        b.addedAt = 1000;
        b.driveModifiedAt = 2000;
        return b;
    }

private Q_SLOTS:
    void opensAndMigrates()
    {
        Database db;
        QVERIFY2(db.open(QStringLiteral(":memory:")), qPrintable(db.lastError()));
        QVERIFY(db.isOpen());
        QCOMPARE(db.schemaVersion(), 1);
        db.close();
        QVERIFY(!db.isOpen());
    }

    void persistsOnDisk()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("lib.sqlite"));
        {
            Database db;
            QVERIFY(db.open(path));
            QVERIFY(db.upsertBook(sampleBook()));
        }
        Database db;
        QVERIFY(db.open(path)); // re-open: migration must be idempotent
        QCOMPARE(db.books().size(), qsizetype(1));
    }

    void twoInstancesAreIndependent()
    {
        Database a, b;
        QVERIFY(a.open(QStringLiteral(":memory:")));
        QVERIFY(b.open(QStringLiteral(":memory:")));
        QVERIFY(a.upsertBook(sampleBook()));
        QCOMPARE(b.books().size(), qsizetype(0));
    }

    void bookCrud()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        BookRecord b = sampleBook();
        QVERIFY(db.upsertBook(b));
        QCOMPARE(db.book(b.key).value(), b);
        QCOMPARE(db.bookByDriveId(b.driveFileId).value(), b);
        QVERIFY(!db.bookByDriveId(QString()));
        QVERIFY(!db.book(QStringLiteral("nope")));

        b.title = QStringLiteral("New title");
        b.coverPath = QStringLiteral("/tmp/c.png");
        QVERIFY(db.upsertBook(b));
        QCOMPARE(db.books().size(), qsizetype(1));
        QCOMPARE(db.book(b.key)->title, QStringLiteral("New title"));

        QVERIFY(db.setLocalPath(b.key, QStringLiteral("/books/x.epub")));
        QVERIFY(db.book(b.key)->isDownloaded());
        QVERIFY(db.touchOpened(b.key, 5555));
        QCOMPARE(db.book(b.key)->lastOpenedAt, 5555);
        QVERIFY(!db.setLocalPath(QStringLiteral("missing"), QStringLiteral("x")));

        QVERIFY(db.removeBook(b.key));
        QVERIFY(!db.removeBook(b.key));
        QVERIFY(db.books().isEmpty());
    }

    void rejectsEmptyKey()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        BookRecord b;
        QVERIFY(!db.upsertBook(b));
        QVERIFY(!db.lastError().isEmpty());
    }

    void booksSortedByTitle()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        BookRecord a = sampleBook(QStringLiteral("1"));
        a.title = QStringLiteral("beta");
        BookRecord b = sampleBook(QStringLiteral("2"));
        b.title = QStringLiteral("Alpha");
        QVERIFY(db.upsertBook(a));
        QVERIFY(db.upsertBook(b));
        const auto books = db.books();
        QCOMPARE(books.at(0).title, QStringLiteral("Alpha"));
        QCOMPARE(books.at(1).title, QStringLiteral("beta"));
    }

    void finishedFlagTracksChangeTime()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(db.upsertBook(sampleBook()));
        QCOMPARE(db.finishedChangedAt(QStringLiteral("abc123")), 0);
        QVERIFY(db.setFinished(QStringLiteral("abc123"), true, 777));
        QVERIFY(db.book(QStringLiteral("abc123"))->finished);
        QCOMPARE(db.finishedChangedAt(QStringLiteral("abc123")), 777);
        // Unknown book: flag change time is still recorded for later sync.
        QVERIFY(!db.setFinished(QStringLiteral("other"), true, 10));
        QCOMPARE(db.finishedChangedAt(QStringLiteral("other")), 10);
    }

    void progress()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(!db.progress(QStringLiteral("k")));
        ReadingProgress p;
        p.bookKey = QStringLiteral("k");
        p.locator = {3, 120, 0.25};
        p.percent = 0.4;
        p.updatedAt = 100;
        p.device = QStringLiteral("laptop");
        QVERIFY(db.saveProgress(p));
        QCOMPARE(db.progress(QStringLiteral("k")).value(), p);

        ReadingProgress older = p;
        older.updatedAt = 50;
        older.percent = 0.1;
        QVERIFY(!db.mergeProgress(older));
        QCOMPARE(db.progress(QStringLiteral("k"))->percent, 0.4);

        ReadingProgress newer = p;
        newer.updatedAt = 200;
        newer.locator.spine = 5;
        QVERIFY(db.mergeProgress(newer));
        QCOMPARE(db.progress(QStringLiteral("k"))->locator.spine, 5);
        QCOMPARE(db.allProgress().size(), qsizetype(1));
    }

    void bookmarks()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        Bookmark b;
        b.id = QStringLiteral("b1");
        b.bookKey = QStringLiteral("k");
        b.locator = {2, 10, 0.1};
        b.label = QStringLiteral("Một đoạn hay");
        b.percent = 0.3;
        b.createdAt = 1;
        b.updatedAt = 1;
        QVERIFY(db.saveBookmark(b));
        Bookmark b2 = b;
        b2.id = QStringLiteral("b2");
        b2.locator = {1, 0, 0};
        QVERIFY(db.saveBookmark(b2));
        auto list = db.bookmarks(QStringLiteral("k"));
        QCOMPARE(list.size(), qsizetype(2));
        QCOMPARE(list.at(0).id, QStringLiteral("b2")); // ordered by position
        QCOMPARE(list.at(1), b);

        QVERIFY(db.deleteBookmark(QStringLiteral("b1"), 99));
        QCOMPARE(db.bookmarks(QStringLiteral("k")).size(), qsizetype(1));
        const auto all = db.bookmarks(QStringLiteral("k"), true);
        QCOMPARE(all.size(), qsizetype(2));
        const auto tomb = std::find_if(all.begin(), all.end(), [](const Bookmark &x) { return x.id == QLatin1String("b1"); });
        QVERIFY(tomb->deleted);
        QCOMPARE(tomb->updatedAt, 99);
        QVERIFY(!db.deleteBookmark(QStringLiteral("nope"), 1));
        QCOMPARE(db.allBookmarks(false).size(), qsizetype(1));
        QCOMPARE(db.allBookmarks(true).size(), qsizetype(2));
    }

    void highlights()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        Highlight h;
        h.id = QStringLiteral("h1");
        h.bookKey = QStringLiteral("k");
        h.spine = 1;
        h.start = 5;
        h.end = 20;
        h.text = QStringLiteral("quoted text");
        h.color = QStringLiteral("green");
        h.note = QStringLiteral("ghi chú");
        h.createdAt = 3;
        h.updatedAt = 4;
        QVERIFY(db.saveHighlight(h));
        QCOMPARE(db.highlights(QStringLiteral("k")).value(0), h);
        h.color = QStringLiteral("pink");
        h.updatedAt = 8;
        QVERIFY(db.saveHighlight(h));
        QCOMPARE(db.highlights(QStringLiteral("k")).value(0).color, QStringLiteral("pink"));
        QVERIFY(db.deleteHighlight(QStringLiteral("h1"), 10));
        QVERIFY(db.highlights(QStringLiteral("k")).isEmpty());
        QCOMPARE(db.highlights(QStringLiteral("k"), true).size(), qsizetype(1));
        QCOMPARE(db.allHighlights(true).size(), qsizetype(1));
        QCOMPARE(db.allHighlights(false).size(), qsizetype(0));
    }

    void purgeTombstones()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        for (int i = 0; i < 3; ++i) {
            Bookmark b;
            b.id = QString::number(i);
            b.bookKey = QStringLiteral("k");
            b.updatedAt = 10;
            QVERIFY(db.saveBookmark(b));
        }
        QVERIFY(db.deleteBookmark(QStringLiteral("0"), 100));
        QVERIFY(db.deleteBookmark(QStringLiteral("1"), 500));
        QCOMPARE(db.purgeTombstones(200), 1);
        QCOMPARE(db.allBookmarks(true).size(), qsizetype(2));
    }

    void meta()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QCOMPARE(db.meta(QStringLiteral("x"), QStringLiteral("def")), QStringLiteral("def"));
        QVERIFY(db.setMeta(QStringLiteral("x"), QStringLiteral("1")));
        QVERIFY(db.setMeta(QStringLiteral("x"), QStringLiteral("2")));
        QCOMPARE(db.meta(QStringLiteral("x")), QStringLiteral("2"));
    }

    void transactionsRollBack()
    {
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(db.transaction());
        QVERIFY(db.upsertBook(sampleBook()));
        QVERIFY(db.rollback());
        QVERIFY(db.books().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestDatabase)
#include "tst_database.moc"
