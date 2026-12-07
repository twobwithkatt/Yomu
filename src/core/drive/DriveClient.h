#pragma once

#include "DriveApi.h"

#include <QObject>
#include <QPointer>

#include <functional>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

namespace yomu::drive {

/// Outcome of an asynchronous Drive call.
template<typename T>
struct Result {
    bool ok = false;
    T value{};
    QString error;
    int httpStatus = 0;
    bool unauthorized() const { return httpStatus == 401; }
};

/// Thin asynchronous Google Drive v3 client. Callbacks are invoked on the
/// thread owning the client. The access token is supplied by the caller
/// (see GoogleAuth in the app layer).
class DriveClient : public QObject
{
    Q_OBJECT
public:
    explicit DriveClient(QNetworkAccessManager *nam, QObject *parent = nullptr);

    void setAccessToken(const QString &token) { m_token = token; }
    QString accessToken() const { return m_token; }

    void about(std::function<void(Result<AccountInfo>)> done);
    void listFolders(const QString &nameFilter, std::function<void(Result<QList<DriveFile>>)> done);
    /// Lists every EPUB in a folder, following pagination.
    void listEpubs(const QString &folderId, std::function<void(Result<QList<DriveFile>>)> done);
    void fileMetadata(const QString &fileId, std::function<void(Result<DriveFile>)> done);
    /// Downloads a file to @p destPath (written atomically).
    void download(const QString &fileId, const QString &destPath, std::function<void(Result<QString>)> done,
                  std::function<void(qint64, qint64)> progress = {});

    /// Reads a JSON file from appDataFolder. value = {} when it doesn't exist yet.
    struct AppDataFile {
        std::optional<DriveFile> file;
        QByteArray content;
    };
    void readAppData(const QString &fileName, std::function<void(Result<AppDataFile>)> done);
    /// Creates (when @p existingId is empty) or overwrites an appDataFolder file.
    void writeAppData(const QString &fileName, const QString &existingId, const QByteArray &content,
                      std::function<void(Result<DriveFile>)> done);

    /// Number of requests in flight (for UI spinners/tests).
    int pending() const { return m_pending; }

Q_SIGNALS:
    void unauthorized();
    void busyChanged(bool busy);

private:
    QNetworkRequest request(const QUrl &url) const;
    void track(QNetworkReply *reply);
    template<typename T>
    bool checkReply(QNetworkReply *reply, Result<T> &result);
    void listEpubsPage(const QString &folderId, const QString &pageToken, QList<DriveFile> acc,
                       std::function<void(Result<QList<DriveFile>>)> done);

    QPointer<QNetworkAccessManager> m_nam;
    QString m_token;
    int m_pending = 0;
};

} // namespace yomu::drive
