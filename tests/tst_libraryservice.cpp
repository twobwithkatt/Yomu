#include "FakeNetwork.h"
#include "TestEpub.h"
#include "app/AppSettings.h"
#include "app/LibraryService.h"
#include "drive/DriveClient.h"
#include "library/Database.h"
#include "util/FileHash.h"

#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace yomu;
using yomu::test::EpubBuilder;
using yomu::test::FakeNam;

namespace {
drive::DriveFile driveFile(const QString &id, const QString &name, const QString &md5, qint64 size = 1000)
{
    drive::DriveFile f;
    f.id = id;
    f.name = name;
    f.md5 = md5;
    f.size = size;
    f.mimeType = QStringLiteral("application/epub+zip");
    f.modifiedAt = 1234;
    return f;
}
} // namespace

class TestLibraryService : public QObject
{
    Q_OBJECT
private:
    struct Env {
        QTemporaryDir dir;
        Database db;
        std::unique_ptr<AppSettings> settings;
        FakeNam nam;
        std::unique_ptr<drive::DriveClient> client;
        std::unique_ptr<LibraryService> lib;
        Env()
        {
            db.open(QStringLiteral(":memory:"));
            settings = std::make_unique<AppSettings>(new QSettings(dir.filePath(QStringLiteral("s.ini")), QSettings::IniFormat));
            client = std::make_unique<drive::DriveClient>(&nam);
            lib = std::make_unique<LibraryService>(&db, settings.get(), client.get(), dir.filePath(QStringLiteral("data")));
        }
        QString writeEpub(const QString &name, const QString &title, bool cover = true)
        {
            EpubBuilder b;
            b.title(title).author(QStringLiteral("Tác giả")).language(QStringLiteral("vi"));
            b.chapter(QStringLiteral("C1"), QStringLiteral("<p>Nội dung %1</p>").arg(title));
            if (cover)
                b.cover(EpubBuilder::tinyPng());
            const QString path = dir.filePath(name);
            b.writeTo(path);
            return path;
        }
    };

private Q_SLOTS:
    void importValidEpub()
    {
        Env env;
        QSignalSpy imported(env.lib.get(), &LibraryService::bookImported);
        const QString path = env.writeEpub(QStringLiteral("a.epub"), QStringLiteral("Lão Hạc"));
        const QString key = env.lib->importFile(path);
        QCOMPARE(key, md5OfFile(path));
        QCOMPARE(imported.count(), 1);
        const auto rec = env.db.book(key);
        QVERIFY(rec);
        QCOMPARE(rec->title, QStringLiteral("Lão Hạc"));
        QCOMPARE(rec->author, QStringLiteral("Tác giả"));
        QCOMPARE(rec->language, QStringLiteral("vi"));
        QVERIFY(rec->localPath.startsWith(env.lib->booksDir()));
        QVERIFY(QFile::exists(rec->localPath));
        QVERIFY(rec->driveFileId.isEmpty());
        QVERIFY(rec->addedAt > 0);
        QVERIFY(QFile::exists(rec->coverPath));
        QVERIFY(!QImage(rec->coverPath).isNull());
        QCOMPARE(env.lib->model()->rowCount(), 1);
        QCOMPARE(env.lib->localPath(key), rec->localPath);
        QVERIFY(env.lib->storageUsed() > 0);
    }

    void importIsIdempotent()
    {
        Env env;
        const QString path = env.writeEpub(QStringLiteral("a.epub"), QStringLiteral("Once"));
        const QString k1 = env.lib->importFile(path);
        const qint64 added = env.db.book(k1)->addedAt;
        const QString k2 = env.lib->importFile(path);
        QCOMPARE(k1, k2);
        QCOMPARE(env.db.books().size(), qsizetype(1));
        QCOMPARE(env.db.book(k1)->addedAt, added);
    }

    void importInvalidReportsError()
    {
        Env env;
        QSignalSpy errors(env.lib.get(), &LibraryService::errorOccurred);
        const QString junk = env.dir.filePath(QStringLiteral("junk.epub"));
        QFile f(junk);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("definitely not a zip");
        f.close();
        QVERIFY(env.lib->importFile(junk).isEmpty());
        QVERIFY(env.lib->importFile(env.dir.filePath(QStringLiteral("missing.epub"))).isEmpty());
        QCOMPARE(errors.count(), 2);
        QVERIFY(!env.lib->lastError().isEmpty());
        QVERIFY(env.db.books().isEmpty());
    }

    void importUrlsAndDirectories()
    {
        Env env;
        QDir().mkpath(env.dir.filePath(QStringLiteral("folder/sub")));
        env.writeEpub(QStringLiteral("folder/one.epub"), QStringLiteral("One"));
        env.writeEpub(QStringLiteral("folder/sub/two.epub"), QStringLiteral("Two"), false);
        const QString three = env.writeEpub(QStringLiteral("three.epub"), QStringLiteral("Three"));
        const int n = env.lib->importUrls({QUrl::fromLocalFile(env.dir.filePath(QStringLiteral("folder"))), QUrl::fromLocalFile(three)});
        QCOMPARE(n, 3);
        QCOMPARE(env.lib->model()->rowCount(), 3);
    }

    void driveListingAddsUpdatesRemoves()
    {
        Env env;
        QSignalSpy refreshed(env.lib.get(), &LibraryService::driveRefreshed);
        env.lib->applyDriveListing({driveFile(QStringLiteral("f1"), QStringLiteral("Dế_Mèn.epub"), QStringLiteral("md5a")),
                                    driveFile(QStringLiteral("f2"), QStringLiteral("B.epub"), QStringLiteral("md5b")),
                                    driveFile(QStringLiteral("f3"), QStringLiteral("B copy.epub"), QStringLiteral("md5b"))});
        QCOMPARE(refreshed.count(), 1);
        QCOMPARE(refreshed.at(0).at(0).toInt(), 2); // duplicate md5 counted once
        QCOMPARE(env.db.books().size(), qsizetype(2));
        const auto a = env.db.book(QStringLiteral("md5a"));
        QCOMPARE(a->title, QStringLiteral("Dế Mèn"));
        QCOMPARE(a->driveFileId, QStringLiteral("f1"));
        QCOMPARE(a->size, 1000);
        QVERIFY(!a->isDownloaded());

        // Pretend md5b was downloaded, then both disappear from the folder.
        QVERIFY(env.db.setLocalPath(QStringLiteral("md5b"), env.dir.filePath(QStringLiteral("b.epub"))));
        env.lib->applyDriveListing({});
        QCOMPARE(refreshed.last().at(1).toInt(), 1);
        QVERIFY(!env.db.book(QStringLiteral("md5a")));               // not downloaded -> removed
        QVERIFY(env.db.book(QStringLiteral("md5b")));                // downloaded -> kept
        QVERIFY(env.db.book(QStringLiteral("md5b"))->driveFileId.isEmpty()); // now local
        QCOMPARE(env.lib->model()->rowCount(), 1);
    }

    void driveListingKeepsFinishedFlagFromSync()
    {
        Env env;
        env.db.setFinished(QStringLiteral("md5z"), true, 99); // synced before the book was listed
        env.lib->applyDriveListing({driveFile(QStringLiteral("fz"), QStringLiteral("Z.epub"), QStringLiteral("md5z"))});
        QVERIFY(env.db.book(QStringLiteral("md5z"))->finished);
    }

    void refreshDriveUsesConfiguredFolder()
    {
        Env env;
        env.lib->refreshDrive(); // no folder configured: nothing happens
        QCOMPARE(env.nam.requests.size(), qsizetype(0));
        env.settings->setDriveFolderId(QStringLiteral("FOLDER"));
        env.nam.route("GET", QStringLiteral("'FOLDER' in parents"),
                      {200, R"({"files":[{"id":"x","name":"x.epub","mimeType":"application/epub+zip","md5Checksum":"AA11"}]})"});
        QSignalSpy refreshing(env.lib.get(), &LibraryService::refreshingChanged);
        env.lib->refreshDrive();
        QVERIFY(env.lib->refreshing());
        QVERIFY(test::waitFor([&] { return !env.lib->refreshing(); }));
        QCOMPARE(refreshing.count(), 2);
        QVERIFY(env.db.book(QStringLiteral("aa11")));
    }

    void refreshDriveError()
    {
        Env env;
        env.settings->setDriveFolderId(QStringLiteral("FOLDER"));
        env.nam.route("GET", QStringLiteral("/files"), {404, R"({"error":{"message":"File not found: FOLDER."}})"});
        QSignalSpy errors(env.lib.get(), &LibraryService::errorOccurred);
        env.lib->refreshDrive();
        QVERIFY(errors.wait());
        QVERIFY(errors.at(0).at(0).toString().contains(QStringLiteral("File not found")));
    }

    void downloadFromDrive()
    {
        Env env;
        EpubBuilder b;
        b.title(QStringLiteral("Downloaded Title")).author(QStringLiteral("Someone"));
        b.chapter(QStringLiteral("c"), QStringLiteral("<p>x</p>"));
        b.cover(EpubBuilder::tinyPng());
        const QByteArray epub = b.build();
        const QString key = md5OfData(epub);
        env.nam.route("GET", QStringLiteral("/files/F1"), {200, epub, "application/epub+zip"});
        env.lib->applyDriveListing({driveFile(QStringLiteral("F1"), QStringLiteral("file.epub"), key)});
        QSignalSpy done(env.lib.get(), &LibraryService::bookDownloaded);
        env.lib->download(key);
        QVERIFY(env.lib->isDownloading(key));
        QCOMPARE(env.lib->activeDownloads(), 1);
        env.lib->download(key); // second request ignored while in flight
        QVERIFY(done.wait());
        QCOMPARE(env.lib->activeDownloads(), 0);
        const auto rec = env.db.book(key);
        QVERIFY(rec->isDownloaded());
        QCOMPARE(rec->title, QStringLiteral("Downloaded Title"));
        QCOMPARE(rec->author, QStringLiteral("Someone"));
        QVERIFY(QFile::exists(rec->coverPath));
        QCOMPARE(env.nam.requests.size(), qsizetype(1));
        QCOMPARE(env.lib->model()->getByKey(key).value(QStringLiteral("downloaded")).toBool(), true);

        // Already downloaded: emits immediately, no request.
        env.lib->download(key);
        QCOMPARE(done.count(), 2);
        QCOMPARE(env.nam.requests.size(), qsizetype(1));

        // Remove the downloaded copy: the Drive entry stays.
        env.lib->removeDownload(key);
        QVERIFY(!env.db.book(key)->isDownloaded());
        QVERIFY(!QFile::exists(rec->localPath));
        QVERIFY(env.lib->localPath(key).isEmpty());
    }

    void downloadInvalidFile()
    {
        Env env;
        env.nam.route("GET", QStringLiteral("/files/F1"), {200, "garbage", "application/epub+zip"});
        env.lib->applyDriveListing({driveFile(QStringLiteral("F1"), QStringLiteral("bad.epub"), QStringLiteral("bad"))});
        QSignalSpy errors(env.lib.get(), &LibraryService::errorOccurred);
        env.lib->download(QStringLiteral("bad"));
        QVERIFY(errors.wait());
        QVERIFY(!env.db.book(QStringLiteral("bad"))->isDownloaded());
        QVERIFY(!QFile::exists(env.lib->booksDir() + QStringLiteral("/bad.epub")));
    }

    void removeLocalBookAndFinished()
    {
        Env env;
        const QString key = env.lib->importFile(env.writeEpub(QStringLiteral("a.epub"), QStringLiteral("A")));
        env.lib->setFinished(key, true);
        QVERIFY(env.db.book(key)->finished);
        QVERIFY(env.db.finishedChangedAt(key) > 0);
        QCOMPARE(env.lib->model()->getByKey(key).value(QStringLiteral("status")).toString(), QStringLiteral("finished"));
        env.lib->markOpened(key);
        QVERIFY(env.db.book(key)->lastOpenedAt > 0);
        const QString path = env.db.book(key)->localPath;
        const QString cover = env.db.book(key)->coverPath;
        env.lib->removeDownload(key); // local-only: removes the whole book
        QVERIFY(!env.db.book(key));
        QVERIFY(!QFile::exists(path));
        QVERIFY(!QFile::exists(cover));
        QCOMPARE(env.lib->model()->rowCount(), 0);
    }
};

QTEST_MAIN(TestLibraryService)
#include "tst_libraryservice.moc"
