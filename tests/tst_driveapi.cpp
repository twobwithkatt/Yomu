#include "drive/DriveApi.h"

#include <QJsonDocument>
#include <QTimeZone>
#include <QJsonObject>
#include <QTest>
#include <QUrlQuery>

using namespace yomu;
using namespace yomu::drive;

namespace {
QString q(const QUrl &url, const QString &key)
{
    return QUrlQuery(url).queryItemValue(key, QUrl::FullyDecoded);
}
} // namespace

class TestDriveApi : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void escapeQueryValue()
    {
        QCOMPARE(drive::escapeQueryValue(QStringLiteral("Tom's \\ books")), QStringLiteral("Tom\\'s \\\\ books"));
    }

    void extractFolderId_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("id");
        QTest::newRow("raw id") << "1AbCdEfGhIjKlMnOp_-Qr" << "1AbCdEfGhIjKlMnOp_-Qr";
        QTest::newRow("share link") << "https://drive.google.com/drive/folders/1AbCdEfGhIjK_-x?usp=sharing" << "1AbCdEfGhIjK_-x";
        QTest::newRow("user link") << "https://drive.google.com/drive/u/0/folders/0BxyzABCDEFG12" << "0BxyzABCDEFG12";
        QTest::newRow("open id") << "https://drive.google.com/open?id=1Zz9Yy8Xx7Ww6" << "1Zz9Yy8Xx7Ww6";
        QTest::newRow("whitespace") << "  1AbCdEfGhIjKlMn  " << "1AbCdEfGhIjKlMn";
        QTest::newRow("empty") << "" << "";
        QTest::newRow("garbage") << "hello world" << "";
        QTest::newRow("too short") << "abc" << "";
    }
    void extractFolderId()
    {
        QFETCH(QString, input);
        QFETCH(QString, id);
        const auto result = drive::extractFolderId(input);
        if (id.isEmpty())
            QVERIFY(!result);
        else
            QCOMPARE(result.value(), id);
    }

    void listFoldersUrl()
    {
        const QUrl url = drive::listFoldersUrl(QStringLiteral("Sách + truyện's"), QStringLiteral("tok"));
        QCOMPARE(url.host(), QStringLiteral("www.googleapis.com"));
        QCOMPARE(url.path(), QStringLiteral("/drive/v3/files"));
        QCOMPARE(q(url, QStringLiteral("q")),
                 QStringLiteral("mimeType = 'application/vnd.google-apps.folder' and trashed = false and name contains 'Sách + truyện\\'s'"));
        QCOMPARE(q(url, QStringLiteral("pageToken")), QStringLiteral("tok"));
        QVERIFY(q(url, QStringLiteral("fields")).contains(QStringLiteral("nextPageToken")));
        // '+' must be percent-encoded, never sent literally (Google reads '+' as space).
        QVERIFY(url.toEncoded().contains("%2B"));
        QVERIFY(!url.query(QUrl::FullyEncoded).contains(QLatin1Char('+')));
    }

    void listFoldersWithoutFilter()
    {
        const QUrl url = drive::listFoldersUrl(QString());
        QVERIFY(!q(url, QStringLiteral("q")).contains(QStringLiteral("name contains")));
        QVERIFY(!QUrlQuery(url).hasQueryItem(QStringLiteral("pageToken")));
    }

    void listEpubsUrl()
    {
        const QUrl url = drive::listEpubsUrl(QStringLiteral("FOLDER1"));
        QCOMPARE(q(url, QStringLiteral("q")),
                 QStringLiteral("'FOLDER1' in parents and trashed = false and (mimeType = 'application/epub+zip' or name contains '.epub')"));
        QCOMPARE(q(url, QStringLiteral("supportsAllDrives")), QStringLiteral("true"));
    }

    void otherUrls()
    {
        QCOMPARE(drive::downloadUrl(QStringLiteral("abc")).path(), QStringLiteral("/drive/v3/files/abc"));
        QCOMPARE(q(drive::downloadUrl(QStringLiteral("abc")), QStringLiteral("alt")), QStringLiteral("media"));
        QCOMPARE(drive::fileMetadataUrl(QStringLiteral("abc")).path(), QStringLiteral("/drive/v3/files/abc"));
        const QUrl find = drive::findAppDataUrl(QStringLiteral("yomu-sync.json"));
        QCOMPARE(q(find, QStringLiteral("spaces")), QStringLiteral("appDataFolder"));
        QCOMPARE(q(find, QStringLiteral("q")), QStringLiteral("name = 'yomu-sync.json' and trashed = false"));
        QCOMPARE(drive::createAppDataUploadUrl().path(), QStringLiteral("/upload/drive/v3/files"));
        QCOMPARE(q(drive::createAppDataUploadUrl(), QStringLiteral("uploadType")), QStringLiteral("multipart"));
        QCOMPARE(drive::updateMediaUrl(QStringLiteral("F")).path(), QStringLiteral("/upload/drive/v3/files/F"));
        QCOMPARE(q(drive::updateMediaUrl(QStringLiteral("F")), QStringLiteral("uploadType")), QStringLiteral("media"));
        QCOMPARE(drive::aboutUrl().path(), QStringLiteral("/drive/v3/about"));
    }

    void parseFileList()
    {
        const QByteArray json = R"({
            "nextPageToken": "next",
            "files": [
              {"id": "1", "name": "Book One.epub", "mimeType": "application/epub+zip",
               "md5Checksum": "ABCDEF", "size": "123456789012", "modifiedTime": "2026-11-02T10:20:30.456Z",
               "shared": true, "owners": [{"displayName": "Lan"}]},
              {"id": "2", "name": "Folder", "mimeType": "application/vnd.google-apps.folder"}
            ]})";
        QString error;
        const auto page = drive::parseFileList(json, &error);
        QVERIFY2(page, qPrintable(error));
        QCOMPARE(page->nextPageToken, QStringLiteral("next"));
        QCOMPARE(page->files.size(), qsizetype(2));
        const DriveFile &f = page->files.at(0);
        QCOMPARE(f.id, QStringLiteral("1"));
        QCOMPARE(f.md5, QStringLiteral("abcdef"));
        QCOMPARE(f.size, 123456789012LL);
        QCOMPARE(f.modifiedAt, QDateTime(QDate(2026, 11, 2), QTime(10, 20, 30, 456), QTimeZone::utc()).toMSecsSinceEpoch());
        QVERIFY(f.shared);
        QCOMPARE(f.ownerName, QStringLiteral("Lan"));
        QVERIFY(f.isEpub());
        QVERIFY(!f.isFolder());
        QVERIFY(page->files.at(1).isFolder());
        QVERIFY(!page->files.at(1).isEpub());
    }

    void parseFileListErrors()
    {
        QString error;
        QVERIFY(!drive::parseFileList("not json", &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!drive::parseFileList("{\"kind\":\"x\"}", &error));
        QVERIFY(drive::parseFileList("{\"files\":[]}")->files.isEmpty());
    }

    void epubDetectionByExtension()
    {
        DriveFile f;
        f.name = QStringLiteral("x.EPUB");
        f.mimeType = QStringLiteral("application/octet-stream");
        QVERIFY(f.isEpub());
    }

    void parseFileAndAbout()
    {
        QVERIFY(drive::parseFile("{\"id\":\"z\",\"name\":\"n\"}"));
        QVERIFY(!drive::parseFile("{\"name\":\"n\"}"));
        const auto about = drive::parseAbout(
            R"({"user":{"displayName":"Minh","emailAddress":"m@example.com","photoLink":"https:\/\/p"}})");
        QCOMPARE(about->displayName, QStringLiteral("Minh"));
        QCOMPARE(about->email, QStringLiteral("m@example.com"));
        QCOMPARE(about->photoUrl, QStringLiteral("https://p"));
    }

    void parseErrorMessage()
    {
        QCOMPARE(drive::parseErrorMessage(R"({"error":{"code":403,"message":"Rate limit"}})"), QStringLiteral("Rate limit"));
        QCOMPARE(drive::parseErrorMessage(R"({"error":"invalid_grant","error_description":"Token expired"})"),
                 QStringLiteral("Token expired"));
        QCOMPARE(drive::parseErrorMessage(R"({"error":"invalid_grant"})"), QStringLiteral("invalid_grant"));
        QVERIFY(drive::parseErrorMessage("<html>").isEmpty());
    }

    void multipartBody()
    {
        QByteArray contentType;
        const QByteArray body = drive::buildMultipartUpload("{\"name\":\"a\"}", "{\"x\":1}", "application/json", &contentType, "BND");
        QCOMPARE(contentType, QByteArray("multipart/related; boundary=BND"));
        QCOMPARE(body, QByteArray("--BND\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n{\"name\":\"a\"}\r\n"
                                  "--BND\r\nContent-Type: application/json\r\n\r\n{\"x\":1}\r\n--BND--\r\n"));
    }
};

QTEST_GUILESS_MAIN(TestDriveApi)
#include "tst_driveapi.moc"
