#include "FakeNetwork.h"
#include "drive/DriveClient.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace yomu;
using namespace yomu::drive;
using yomu::test::FakeNam;
using yomu::test::FakeResponse;
using yomu::test::RecordedRequest;

class TestDriveClient : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void sendsBearerToken()
    {
        FakeNam nam;
        nam.route("GET", QStringLiteral("/about"), {200, R"({"user":{"displayName":"An"}})"});
        DriveClient client(&nam);
        client.setAccessToken(QStringLiteral("TOKEN123"));
        std::optional<Result<AccountInfo>> got;
        client.about([&](Result<AccountInfo> r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY(got->ok);
        QCOMPARE(got->value.displayName, QStringLiteral("An"));
        QCOMPARE(nam.requests.size(), qsizetype(1));
        QCOMPARE(nam.requests.at(0).request.rawHeader("Authorization"), QByteArray("Bearer TOKEN123"));
    }

    void listEpubsFollowsPagination()
    {
        FakeNam nam;
        nam.route(
            [](const RecordedRequest &r) { return r.url.path().endsWith(QLatin1String("/files")); },
            [](const RecordedRequest &r) {
                const QString token = QUrlQuery(r.url).queryItemValue(QStringLiteral("pageToken"));
                if (token.isEmpty())
                    return FakeResponse{200, R"({"nextPageToken":"p2","files":[{"id":"a","name":"a.epub","mimeType":"application/epub+zip"},{"id":"f","name":"sub","mimeType":"application/vnd.google-apps.folder"}]})"};
                return FakeResponse{200, R"({"files":[{"id":"b","name":"b.EPUB","mimeType":"application/octet-stream"},{"id":"c","name":"notes.txt","mimeType":"text/plain"}]})"};
            });
        DriveClient client(&nam);
        std::optional<Result<QList<DriveFile>>> got;
        client.listEpubs(QStringLiteral("folder"), [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY2(got->ok, qPrintable(got->error));
        QCOMPARE(got->value.size(), qsizetype(2));
        QCOMPARE(got->value.at(0).id, QStringLiteral("a"));
        QCOMPARE(got->value.at(1).id, QStringLiteral("b"));
        QCOMPARE(nam.requests.size(), qsizetype(2));
    }

    void errorsAreReported()
    {
        FakeNam nam;
        nam.route("GET", QStringLiteral("/files"), {403, R"({"error":{"code":403,"message":"The user does not have sufficient permissions"}})"});
        DriveClient client(&nam);
        std::optional<Result<QList<DriveFile>>> got;
        client.listFolders(QString(), [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY(!got->ok);
        QCOMPARE(got->httpStatus, 403);
        QCOMPARE(got->error, QStringLiteral("The user does not have sufficient permissions"));
    }

    void unauthorizedEmitsSignal()
    {
        FakeNam nam;
        nam.route("GET", QStringLiteral("/files"), {401, R"({"error":{"code":401,"message":"Invalid Credentials"}})"});
        DriveClient client(&nam);
        QSignalSpy spy(&client, &DriveClient::unauthorized);
        std::optional<Result<DriveFile>> got;
        client.fileMetadata(QStringLiteral("x"), [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY(got->unauthorized());
        QCOMPARE(spy.count(), 1);
    }

    void busySignal()
    {
        FakeNam nam;
        nam.route("GET", QStringLiteral("/about"), {200, R"({"user":{}})"});
        DriveClient client(&nam);
        QSignalSpy spy(&client, &DriveClient::busyChanged);
        bool done = false;
        client.about([&](auto) { done = true; });
        QCOMPARE(client.pending(), 1);
        QVERIFY(test::waitFor([&] { return done && client.pending() == 0; }));
        QCOMPARE(spy.count(), 2);
        QCOMPARE(spy.at(0).at(0).toBool(), true);
        QCOMPARE(spy.at(1).at(0).toBool(), false);
    }

    void downloadWritesFileAtomically()
    {
        QTemporaryDir dir;
        const QString dest = dir.filePath(QStringLiteral("sub/book.epub"));
        FakeNam nam;
        nam.route("GET", QStringLiteral("/files/ID1"), {200, QByteArray(70000, 'e'), "application/epub+zip"});
        DriveClient client(&nam);
        std::optional<Result<QString>> got;
        qint64 lastProgress = -1;
        client.download(QStringLiteral("ID1"), dest, [&](auto r) { got = r; }, [&](qint64 rec, qint64) { lastProgress = rec; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY2(got->ok, qPrintable(got->error));
        QCOMPARE(got->value, dest);
        QFile f(dest);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray(70000, 'e'));
        QCOMPARE(lastProgress, 70000);
        QVERIFY(QUrlQuery(nam.requests.at(0).url).queryItemValue(QStringLiteral("alt")) == QLatin1String("media"));
    }

    void failedDownloadLeavesNoFile()
    {
        QTemporaryDir dir;
        const QString dest = dir.filePath(QStringLiteral("book.epub"));
        FakeNam nam;
        nam.route("GET", QStringLiteral("/files/"), {404, R"({"error":{"message":"File not found"}})"});
        DriveClient client(&nam);
        std::optional<Result<QString>> got;
        client.download(QStringLiteral("nope"), dest, [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY(!got->ok);
        QCOMPARE(got->error, QStringLiteral("File not found"));
        QVERIFY(!QFile::exists(dest));
    }

    void readAppDataMissing()
    {
        FakeNam nam;
        nam.route("GET", QStringLiteral("spaces=appDataFolder"), {200, R"({"files":[]})"});
        DriveClient client(&nam);
        std::optional<Result<DriveClient::AppDataFile>> got;
        client.readAppData(QStringLiteral("yomu-sync.json"), [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY(got->ok);
        QVERIFY(!got->value.file);
        QVERIFY(got->value.content.isEmpty());
    }

    void readAppDataExisting()
    {
        FakeNam nam;
        nam.route("GET", QStringLiteral("spaces=appDataFolder"),
                  {200, R"({"files":[{"id":"APP1","name":"yomu-sync.json","mimeType":"application/json"}]})"});
        nam.route("GET", QStringLiteral("/files/APP1"), {200, R"({"format":"yomu-sync"})"});
        DriveClient client(&nam);
        std::optional<Result<DriveClient::AppDataFile>> got;
        client.readAppData(QStringLiteral("yomu-sync.json"), [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY2(got->ok, qPrintable(got->error));
        QCOMPARE(got->value.file->id, QStringLiteral("APP1"));
        QCOMPARE(got->value.content, QByteArray(R"({"format":"yomu-sync"})"));
    }

    void writeAppDataCreatesWithMultipart()
    {
        FakeNam nam;
        nam.route("POST", QStringLiteral("/upload/drive/v3/files"), {200, R"({"id":"NEW","name":"yomu-sync.json"})"});
        DriveClient client(&nam);
        std::optional<Result<DriveFile>> got;
        client.writeAppData(QStringLiteral("yomu-sync.json"), QString(), "{\"a\":1}", [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY2(got->ok, qPrintable(got->error));
        QCOMPARE(got->value.id, QStringLiteral("NEW"));
        const RecordedRequest &req = nam.requests.at(0);
        QVERIFY(req.request.header(QNetworkRequest::ContentTypeHeader).toByteArray().startsWith("multipart/related; boundary="));
        QVERIFY(req.body.contains("\"parents\":[\"appDataFolder\"]"));
        QVERIFY(req.body.contains("{\"a\":1}"));
    }

    void writeAppDataUpdatesWithPatch()
    {
        FakeNam nam;
        nam.route("PATCH", QStringLiteral("/upload/drive/v3/files/OLD"), {200, R"({"id":"OLD"})"});
        DriveClient client(&nam);
        std::optional<Result<DriveFile>> got;
        client.writeAppData(QStringLiteral("yomu-sync.json"), QStringLiteral("OLD"), "{}", [&](auto r) { got = r; });
        QVERIFY(test::waitFor([&] { return got.has_value(); }));
        QVERIFY2(got->ok, qPrintable(got->error));
        QCOMPARE(nam.requests.at(0).method, QByteArray("PATCH"));
        QCOMPARE(nam.requests.at(0).body, QByteArray("{}"));
    }
};

QTEST_GUILESS_MAIN(TestDriveClient)
#include "tst_driveclient.moc"
