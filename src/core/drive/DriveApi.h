#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

namespace yomu::drive {

inline constexpr auto ApiBase = "https://www.googleapis.com/drive/v3";
inline constexpr auto UploadBase = "https://www.googleapis.com/upload/drive/v3";
inline constexpr auto FolderMime = "application/vnd.google-apps.folder";
inline constexpr auto EpubMime = "application/epub+zip";
inline constexpr auto ScopeReadOnly = "https://www.googleapis.com/auth/drive.readonly";
inline constexpr auto ScopeAppData = "https://www.googleapis.com/auth/drive.appdata";

struct DriveFile {
    QString id;
    QString name;
    QString mimeType;
    QString md5;
    qint64 size = 0;
    qint64 modifiedAt = 0;  ///< ms since epoch
    QString ownerName;
    bool shared = false;

    bool isFolder() const { return mimeType == QLatin1String(FolderMime); }
    bool isEpub() const;
};

struct FileListPage {
    QList<DriveFile> files;
    QString nextPageToken;
};

struct AccountInfo {
    QString displayName;
    QString email;
    QString photoUrl;
};

/// Escapes a value for use inside single quotes in a Drive `q` expression.
QString escapeQueryValue(const QString &value);

/// Extracts a folder id from a share link (".../folders/<id>?usp=sharing",
/// "...open?id=<id>") or returns the input if it already looks like an id.
std::optional<QString> extractFolderId(const QString &linkOrId);

QUrl listFoldersUrl(const QString &nameFilter, const QString &pageToken = {});
QUrl listEpubsUrl(const QString &folderId, const QString &pageToken = {});
QUrl fileMetadataUrl(const QString &fileId);
QUrl downloadUrl(const QString &fileId);
QUrl findAppDataUrl(const QString &fileName);
QUrl aboutUrl();
QUrl createAppDataUploadUrl();
QUrl updateMediaUrl(const QString &fileId);

std::optional<FileListPage> parseFileList(const QByteArray &json, QString *error = nullptr);
std::optional<DriveFile> parseFile(const QByteArray &json, QString *error = nullptr);
std::optional<AccountInfo> parseAbout(const QByteArray &json, QString *error = nullptr);
/// Extracts a human readable message from a Drive error response body.
QString parseErrorMessage(const QByteArray &json);

/// multipart/related body for creating a file with metadata + content.
/// Returns the body; @p contentType receives the Content-Type header value.
QByteArray buildMultipartUpload(const QByteArray &metadataJson, const QByteArray &content,
                                const QByteArray &contentMime, QByteArray *contentType,
                                const QByteArray &boundary = "yomu_boundary_7c1f0a");

} // namespace yomu::drive
