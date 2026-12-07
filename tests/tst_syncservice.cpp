#include "FakeNetwork.h"
#include "app/AppSettings.h"
#include "app/SyncService.h"
#include "drive/DriveClient.h"
#include "library/Database.h"
#include "sync/SyncDocument.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace yomu;
using yomu::test::FakeNam;
using yomu::test::FakeResponse;
using yomu::test::RecordedRequest;

namespace {

/// In-memory stand-in for Drive's appDataFolder.
struct FakeAppData {
    QByteArray content;
    QString id;
    int writes = 0;
    int reads = 0;
    int unauthorizedRemaining = 0;

    void install(FakeNam &nam)
    {
        nam.route([](const RecordedRequest &) { return true; },
                  [this](const RecordedRequest &r) -> FakeResponse {
                      if (unauthorizedRemaining > 0) {
                          --unauthorizedRemaining;
                          return {401, R"({"error":{"code":401,"message":"Invalid Credentials"}})"};
                      }
                      const QString url = QUrl::fromPercentEncoding(r.url.toEncoded());
                      if (r.method == "GET" && url.contains(QStringLiteral("spaces=appDataFolder"))) {
                          ++reads;
                          if (id.isEmpty())
                              return {200, R"({"files":[]})"};
                          return {200, QStringLiteral(R"({"files":[{"id":"%1","name":"yomu-sync.json"}]})").arg(id).toUtf8()};
                      }
                      if (r.method == "GET" && !id.isEmpty() && url.contains(QStringLiteral("/files/") + id))
                          return {200, content};
                      if (r.method == "POST") {
                          ++writes;
                          id = QStringLiteral("APPFILE");
                          const QByteArray body = r.body;
                          // Extract the JSON part after the second Content-Type header.
                          const int ct = body.indexOf("Content-Type: application/json\r\n\r\n");
                          const int start = ct + int(qstrlen("Content-Type: application/json\r\n\r\n"));
                          const int end = body.indexOf("\r\n--", start);
                          content = body.mid(start, end - start);
                          return {200, R"({"id":"APPFILE","name":"yomu-sync.json"})"};
                      }
                      if (r.method == "PATCH") {
                          ++writes;
                          content = r.body;
                          return {200, QStringLiteral(R"({"id":"%1"})").arg(id).toUtf8()};
                      }
                      return {404, R"({"error":{"message":"unexpected"}})"};
                  });
    }
};

ReadingProgress progress(const QString &key, int spine, qint64 at)
{
    ReadingProgress p;
    p.bookKey = key;
    p.locator = {spine, 0, 0};
    p.percent = 0.1 * spine;
    p.updatedAt = at;
    p.device = QStringLiteral("dev");
    return p;
}

} // namespace

class TestSyncService : public QObject
{
    Q_OBJECT
private:
    struct Env {
        QTemporaryDir dir;
        Database db;
        std::unique_ptr<AppSettings> settings;
        FakeNam nam;
        FakeAppData remote;
        std::unique_ptr<drive::DriveClient> client;
        std::unique_ptr<SyncService> sync;
        Env()
        {
            db.open(QStringLiteral(":memory:"));
            settings = std::make_unique<AppSettings>(new QSettings(dir.filePath(QStringLiteral("s.ini")), QSettings::IniFormat));
            client = std::make_unique<drive::DriveClient>(&nam);
            sync = std::make_unique<SyncService>(&db, settings.get(), client.get());
            remote.install(nam);
        }
        bool runSync()
        {
            QSignalSpy spy(sync.get(), &SyncService::syncingChanged);
            sync->syncNow();
            return test::waitFor([&] { return !sync->syncing(); });
        }
    };

private Q_SLOTS:
    void disabledDoesNothing()
    {
        Env env;
        env.sync->syncNow();
        QVERIFY(!env.sync->syncing());
        QCOMPARE(env.nam.requests.size(), qsizetype(0));
    }

    void firstSyncCreatesDocument()
    {
        Env env;
        env.sync->setEnabled(true);
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("book1"), 3, 100)));
        QSignalSpy synced(env.sync.get(), &SyncService::synced);
        QVERIFY(env.runSync());
        QCOMPARE(synced.count(), 1);
        QCOMPARE(synced.at(0).at(1).toBool(), true); // uploaded
        QCOMPARE(env.remote.writes, 1);
        const auto doc = SyncDocument::fromJson(env.remote.content);
        QVERIFY(doc);
        QCOMPARE(doc->books.value(QStringLiteral("book1")).progress->locator.spine, 3);
        QVERIFY(env.sync->lastSyncedAt() > 0);
        QVERIFY(env.sync->lastError().isEmpty());
        QCOMPARE(env.db.meta(QStringLiteral("sync:remoteFileId")), QStringLiteral("APPFILE"));
    }

    void unchangedDocumentIsNotUploaded()
    {
        Env env;
        env.sync->setEnabled(true);
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("book1"), 3, 100)));
        QVERIFY(env.runSync());
        QCOMPARE(env.remote.writes, 1);
        QSignalSpy synced(env.sync.get(), &SyncService::synced);
        QVERIFY(env.runSync());
        QCOMPARE(env.remote.writes, 1);
        QCOMPARE(synced.at(0).at(1).toBool(), false);
    }

    void pullsRemoteChanges()
    {
        Env env;
        env.sync->setEnabled(true);
        SyncDocument remoteDoc;
        remoteDoc.books[QStringLiteral("book1")].progress = progress(QStringLiteral("book1"), 8, 500);
        Bookmark b;
        b.id = QStringLiteral("bm");
        b.bookKey = QStringLiteral("book1");
        b.updatedAt = 400;
        remoteDoc.books[QStringLiteral("book1")].bookmarks.insert(b.id, b);
        env.remote.id = QStringLiteral("EXISTING");
        env.remote.content = remoteDoc.toJson();
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("book1"), 2, 100))); // older locally
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("book2"), 1, 100))); // only local

        QSignalSpy synced(env.sync.get(), &SyncService::synced);
        QVERIFY(env.runSync());
        QCOMPARE(synced.count(), 1);
        QCOMPARE(synced.at(0).at(0).toInt(), 2); // progress + bookmark applied locally
        QCOMPARE(env.db.progress(QStringLiteral("book1"))->locator.spine, 8);
        QCOMPARE(env.db.bookmarks(QStringLiteral("book1")).size(), qsizetype(1));
        // book2 was pushed with PATCH to the existing file.
        QCOMPARE(env.remote.writes, 1);
        QCOMPARE(env.nam.requests.last().method, QByteArray("PATCH"));
        const auto doc = SyncDocument::fromJson(env.remote.content);
        QVERIFY(doc->books.contains(QStringLiteral("book2")));
        QCOMPARE(doc->books.value(QStringLiteral("book1")).progress->locator.spine, 8);
    }

    void refusesToOverwriteUnreadableDocument()
    {
        Env env;
        env.sync->setEnabled(true);
        env.remote.id = QStringLiteral("EXISTING");
        env.remote.content = R"({"format":"yomu-sync","version":999,"books":{}})";
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("book1"), 2, 100)));
        QVERIFY(env.runSync());
        QCOMPARE(env.remote.writes, 0);
        QVERIFY(!env.sync->lastError().isEmpty());
        QCOMPARE(env.sync->lastSyncedAt(), 0);
    }

    void refreshesTokenOn401AndRetries()
    {
        Env env;
        env.sync->setEnabled(true);
        env.remote.unauthorizedRemaining = 1;
        int refreshCalls = 0;
        env.sync->setTokenRefresher([&](std::function<void(bool)> done) {
            ++refreshCalls;
            env.client->setAccessToken(QStringLiteral("fresh"));
            done(true);
        });
        QVERIFY(env.runSync());
        QCOMPARE(refreshCalls, 1);
        QVERIFY(env.sync->lastError().isEmpty());
        QCOMPARE(env.nam.requests.last().request.rawHeader("Authorization"), QByteArray("Bearer fresh"));
    }

    void failedRefreshReportsError()
    {
        Env env;
        env.sync->setEnabled(true);
        env.remote.unauthorizedRemaining = 5;
        env.sync->setTokenRefresher([](std::function<void(bool)> done) { done(false); });
        QVERIFY(env.runSync());
        QVERIFY(env.sync->lastError().contains(QStringLiteral("sign in")));
    }

    void concurrentRequestsCoalesce()
    {
        Env env;
        env.sync->setEnabled(true);
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("b"), 1, 1)));
        QSignalSpy synced(env.sync.get(), &SyncService::synced);
        env.sync->syncNow();
        env.sync->syncNow(); // while running -> one more pass afterwards
        env.sync->syncNow();
        QVERIFY(test::waitFor([&] { return synced.count() == 2 && !env.sync->syncing(); }));
        QTest::qWait(50);
        QCOMPARE(synced.count(), 2);
    }

    void scheduleSyncDebounces()
    {
        Env env;
        env.sync->setEnabled(true);
        env.sync->setDebounceInterval(30);
        QSignalSpy synced(env.sync.get(), &SyncService::synced);
        env.sync->scheduleSync();
        env.sync->scheduleSync();
        env.sync->scheduleSync();
        QVERIFY(synced.wait(2000));
        QTest::qWait(100);
        QCOMPARE(synced.count(), 1);

        env.settings->setAutoSync(false);
        env.sync->scheduleSync();
        QTest::qWait(100);
        QCOMPARE(synced.count(), 1);
    }

    void purgesOldTombstones()
    {
        Env env;
        env.sync->setEnabled(true);
        Bookmark old;
        old.id = QStringLiteral("old");
        old.bookKey = QStringLiteral("b");
        old.deleted = true;
        old.updatedAt = 1000; // 1970
        QVERIFY(env.db.saveBookmark(old));
        QVERIFY(env.db.saveProgress(progress(QStringLiteral("b"), 1, 1)));
        QVERIFY(env.runSync());
        QVERIFY(env.db.bookmarks(QStringLiteral("b"), true).isEmpty());
        QVERIFY(!env.remote.content.contains("\"old\""));
    }
};

QTEST_GUILESS_MAIN(TestSyncService)
#include "tst_syncservice.moc"
