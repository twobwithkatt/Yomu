#include "app/LibraryModel.h"
#include "library/Database.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace yomu;

namespace {
BookRecord book(const QString &key, const QString &title, const QString &author, qint64 added, qint64 opened = 0,
                bool local = false)
{
    BookRecord b;
    b.key = key;
    b.title = title;
    b.author = author;
    b.addedAt = added;
    b.lastOpenedAt = opened;
    if (!local)
        b.driveFileId = QStringLiteral("d-") + key;
    return b;
}
} // namespace

class TestLibraryModel : public QObject
{
    Q_OBJECT
private:
    Database m_db;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_db.open(QStringLiteral(":memory:")));
        QVERIFY(m_db.upsertBook(book(QStringLiteral("a"), QStringLiteral("Số đỏ"), QStringLiteral("Vũ Trọng Phụng"), 100, 500)));
        QVERIFY(m_db.upsertBook(book(QStringLiteral("b"), QStringLiteral("Alpha"), QStringLiteral("Zed"), 300)));
        BookRecord c = book(QStringLiteral("c"), QStringLiteral("Bỉ vỏ"), QStringLiteral("Nguyên Hồng"), 200, 900, true);
        c.localPath = QStringLiteral("/x/c.epub");
        c.coverPath = QStringLiteral("/x/c.jpg");
        QVERIFY(m_db.upsertBook(c));
        BookRecord d = book(QStringLiteral("d"), QStringLiteral("Done"), QStringLiteral("Author"), 50);
        d.finished = true;
        QVERIFY(m_db.upsertBook(d));
        ReadingProgress p;
        p.bookKey = QStringLiteral("a");
        p.percent = 0.25;
        p.updatedAt = 1;
        QVERIFY(m_db.saveProgress(p));
        p.bookKey = QStringLiteral("c");
        p.percent = 0.75;
        QVERIFY(m_db.saveProgress(p));
    }

    void rolesAndStatus()
    {
        LibraryModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy countSpy(&model, &LibraryModel::countChanged);
        model.reload(m_db);
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(model.count(), 4);
        QCOMPARE(countSpy.count(), 1);
        const QVariantMap a = model.getByKey(QStringLiteral("a"));
        QCOMPARE(a.value(QStringLiteral("title")).toString(), QStringLiteral("Số đỏ"));
        QCOMPARE(a.value(QStringLiteral("percent")).toDouble(), 0.25);
        QCOMPARE(a.value(QStringLiteral("status")).toString(), QStringLiteral("reading"));
        QCOMPARE(a.value(QStringLiteral("source")).toString(), QStringLiteral("drive"));
        QCOMPARE(a.value(QStringLiteral("downloaded")).toBool(), false);
        QCOMPARE(a.value(QStringLiteral("searchText")).toString(), QStringLiteral("so do vu trong phung "));
        const QVariantMap c = model.getByKey(QStringLiteral("c"));
        QCOMPARE(c.value(QStringLiteral("source")).toString(), QStringLiteral("local"));
        QCOMPARE(c.value(QStringLiteral("downloaded")).toBool(), true);
        QCOMPARE(c.value(QStringLiteral("coverUrl")).toUrl(), QUrl::fromLocalFile(QStringLiteral("/x/c.jpg")));
        QCOMPARE(model.getByKey(QStringLiteral("b")).value(QStringLiteral("status")).toString(), QStringLiteral("unread"));
        QCOMPARE(model.getByKey(QStringLiteral("d")).value(QStringLiteral("status")).toString(), QStringLiteral("finished"));
        QVERIFY(model.get(99).isEmpty());
        QVERIFY(model.getByKey(QStringLiteral("zz")).isEmpty());
        QCOMPARE(model.roleNames().value(LibraryModel::CoverUrlRole), QByteArray("coverUrl"));
    }

    void statusFor()
    {
        BookRecord b;
        QCOMPARE(LibraryModel::statusFor(b, 0.0, false), QStringLiteral("unread"));
        QCOMPARE(LibraryModel::statusFor(b, 0.0, true), QStringLiteral("unread"));
        QCOMPARE(LibraryModel::statusFor(b, 0.1, true), QStringLiteral("reading"));
        b.finished = true;
        QCOMPARE(LibraryModel::statusFor(b, 0.1, true), QStringLiteral("finished"));
    }

    void refreshAndDownloadState()
    {
        LibraryModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.reload(m_db);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        model.setDownloadState(QStringLiteral("b"), true, 0.5);
        QCOMPARE(changed.count(), 1);
        QVariantMap b = model.getByKey(QStringLiteral("b"));
        QVERIFY(b.value(QStringLiteral("downloading")).toBool());
        QCOMPARE(b.value(QStringLiteral("downloadProgress")).toDouble(), 0.5);
        // Download state survives reloads.
        model.reload(m_db);
        QVERIFY(model.getByKey(QStringLiteral("b")).value(QStringLiteral("downloading")).toBool());
        model.setDownloadState(QStringLiteral("b"), false, 0);
        QVERIFY(!model.getByKey(QStringLiteral("b")).value(QStringLiteral("downloading")).toBool());

        // Insert / update / remove through refreshBook.
        Database db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        LibraryModel m2;
        QAbstractItemModelTester tester2(&m2, QAbstractItemModelTester::FailureReportingMode::QtTest);
        m2.reload(db);
        QVERIFY(db.upsertBook(book(QStringLiteral("n"), QStringLiteral("New"), QString(), 1)));
        m2.refreshBook(db, QStringLiteral("n"));
        QCOMPARE(m2.rowCount(), 1);
        BookRecord n = *db.book(QStringLiteral("n"));
        n.title = QStringLiteral("Renamed");
        QVERIFY(db.upsertBook(n));
        m2.refreshBook(db, QStringLiteral("n"));
        QCOMPARE(m2.get(0).value(QStringLiteral("title")).toString(), QStringLiteral("Renamed"));
        QVERIFY(db.removeBook(QStringLiteral("n")));
        m2.refreshBook(db, QStringLiteral("n"));
        QCOMPARE(m2.rowCount(), 0);
        m2.refreshBook(db, QStringLiteral("missing")); // no-op
    }

    void proxyFilters_data()
    {
        QTest::addColumn<QString>("filter");
        QTest::addColumn<QString>("search");
        QTest::addColumn<QStringList>("keys");
        QTest::newRow("all") << "all" << "" << QStringList{"c", "a", "b", "d"};
        QTest::newRow("reading") << "reading" << "" << QStringList{"c", "a"};
        QTest::newRow("unread") << "unread" << "" << QStringList{"b"};
        QTest::newRow("finished") << "finished" << "" << QStringList{"d"};
        QTest::newRow("downloaded") << "downloaded" << "" << QStringList{"c"};
        QTest::newRow("local") << "local" << "" << QStringList{"c"};
        QTest::newRow("drive") << "drive" << "" << QStringList{"a", "b", "d"};
        QTest::newRow("search no accents") << "all" << "so do" << QStringList{"a"};
        QTest::newRow("search author") << "all" << "NGUYEN" << QStringList{"c"};
        QTest::newRow("search words any order") << "all" << "phung vu" << QStringList{"a"};
        QTest::newRow("search none") << "all" << "xyz" << QStringList{};
        QTest::newRow("search + filter") << "unread" << "alpha" << QStringList{"b"};
    }
    void proxyFilters()
    {
        QFETCH(QString, filter);
        QFETCH(QString, search);
        QFETCH(QStringList, keys);
        LibraryModel model;
        model.reload(m_db);
        LibraryProxyModel proxy;
        QAbstractItemModelTester tester(&proxy, QAbstractItemModelTester::FailureReportingMode::QtTest);
        proxy.setSourceModel(&model);
        proxy.setFilter(filter);
        proxy.setSearch(search);
        QStringList got;
        for (int i = 0; i < proxy.rowCount(); ++i)
            got << proxy.get(i).value(QStringLiteral("key")).toString();
        QCOMPARE(got, keys);
        QCOMPARE(proxy.count(), int(keys.size()));
    }

    void proxySorts_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QStringList>("keys");
        QTest::newRow("recent") << "recent" << QStringList{"c", "a", "b", "d"}; // opened desc, then added desc
        QTest::newRow("title") << "title" << QStringList{"b", "c", "d", "a"};
        QTest::newRow("author") << "author" << QStringList{"d", "c", "a", "b"};
        QTest::newRow("added") << "added" << QStringList{"b", "c", "a", "d"};
        QTest::newRow("progress") << "progress" << QStringList{"c", "a", "b", "d"};
    }
    void proxySorts()
    {
        QFETCH(QString, mode);
        QFETCH(QStringList, keys);
        LibraryModel model;
        model.reload(m_db);
        LibraryProxyModel proxy;
        proxy.setSourceModel(&model);
        QSignalSpy spy(&proxy, &LibraryProxyModel::sortModeChanged);
        proxy.setSortMode(mode);
        QStringList got;
        for (int i = 0; i < proxy.rowCount(); ++i)
            got << proxy.get(i).value(QStringLiteral("key")).toString();
        QCOMPARE(got, keys);
        QCOMPARE(spy.count(), mode == QLatin1String("recent") ? 0 : 1);
        QVERIFY(proxy.get(-1).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestLibraryModel)
#include "tst_librarymodel.moc"
