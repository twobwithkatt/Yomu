#include "DriveApi.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrlQuery>

namespace yomu::drive {

namespace {

const QString FileFields = QStringLiteral(
    "id,name,mimeType,md5Checksum,size,modifiedTime,shared,owners(displayName)");

using Params = QList<QPair<QString, QString>>;

/// Builds a URL with every query value fully percent-encoded (QUrlQuery leaves
/// '+' alone, which Google decodes as a space).
QUrl makeUrl(const QString &base, const Params &params)
{
    QStringList parts;
    for (const auto &[k, v] : params)
        parts.append(QString::fromLatin1(QUrl::toPercentEncoding(k) + '=' + QUrl::toPercentEncoding(v)));
    QUrl url(base);
    url.setQuery(parts.join(QLatin1Char('&')), QUrl::StrictMode);
    return url;
}

QUrl apiUrl(const QString &path, const Params &params)
{
    return makeUrl(QString::fromLatin1(ApiBase) + path, params);
}

DriveFile fileFromJson(const QJsonObject &o)
{
    DriveFile f;
    f.id = o.value(QStringLiteral("id")).toString();
    f.name = o.value(QStringLiteral("name")).toString();
    f.mimeType = o.value(QStringLiteral("mimeType")).toString();
    f.md5 = o.value(QStringLiteral("md5Checksum")).toString().toLower();
    // Drive returns int64 values as strings.
    const QJsonValue size = o.value(QStringLiteral("size"));
    f.size = size.isString() ? size.toString().toLongLong() : qint64(size.toDouble());
    const QString modified = o.value(QStringLiteral("modifiedTime")).toString();
    if (!modified.isEmpty())
        f.modifiedAt = QDateTime::fromString(modified, Qt::ISODateWithMs).toMSecsSinceEpoch();
    f.shared = o.value(QStringLiteral("shared")).toBool();
    const QJsonArray owners = o.value(QStringLiteral("owners")).toArray();
    if (!owners.isEmpty())
        f.ownerName = owners.first().toObject().value(QStringLiteral("displayName")).toString();
    return f;
}

std::optional<QJsonObject> parseObject(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = pe.error != QJsonParseError::NoError ? pe.errorString() : QStringLiteral("Unexpected response");
        return std::nullopt;
    }
    return doc.object();
}

} // namespace

bool DriveFile::isEpub() const
{
    return mimeType == QLatin1String(EpubMime) || name.endsWith(QLatin1String(".epub"), Qt::CaseInsensitive);
}

QString escapeQueryValue(const QString &value)
{
    QString out = value;
    out.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    out.replace(QLatin1Char('\''), QLatin1String("\\'"));
    return out;
}

std::optional<QString> extractFolderId(const QString &linkOrId)
{
    const QString input = linkOrId.trimmed();
    if (input.isEmpty())
        return std::nullopt;
    static const QRegularExpression idOnly(QStringLiteral("^[A-Za-z0-9_-]{10,}$"));
    if (idOnly.match(input).hasMatch())
        return input;
    static const QRegularExpression folders(QStringLiteral("/folders/([A-Za-z0-9_-]{10,})"));
    if (const auto m = folders.match(input); m.hasMatch())
        return m.captured(1);
    const QUrl url(input);
    if (url.isValid()) {
        const QString id = QUrlQuery(url).queryItemValue(QStringLiteral("id"));
        if (idOnly.match(id).hasMatch())
            return id;
    }
    return std::nullopt;
}

QUrl listFoldersUrl(const QString &nameFilter, const QString &pageToken)
{
    QString q = QStringLiteral("mimeType = '%1' and trashed = false").arg(QLatin1String(FolderMime));
    if (!nameFilter.trimmed().isEmpty())
        q += QStringLiteral(" and name contains '%1'").arg(escapeQueryValue(nameFilter.trimmed()));
    Params query;
    query.append({QStringLiteral("q"), q});
    query.append({QStringLiteral("fields"), QStringLiteral("nextPageToken,files(%1)").arg(FileFields)});
    query.append({QStringLiteral("orderBy"), QStringLiteral("name")});
    query.append({QStringLiteral("pageSize"), QStringLiteral("100")});
    query.append({QStringLiteral("includeItemsFromAllDrives"), QStringLiteral("true")});
    query.append({QStringLiteral("supportsAllDrives"), QStringLiteral("true")});
    if (!pageToken.isEmpty())
        query.append({QStringLiteral("pageToken"), pageToken});
    return apiUrl(QStringLiteral("/files"), query);
}

QUrl listEpubsUrl(const QString &folderId, const QString &pageToken)
{
    const QString q = QStringLiteral("'%1' in parents and trashed = false and (mimeType = '%2' or name contains '.epub')")
                          .arg(escapeQueryValue(folderId), QLatin1String(EpubMime));
    Params query;
    query.append({QStringLiteral("q"), q});
    query.append({QStringLiteral("fields"), QStringLiteral("nextPageToken,files(%1)").arg(FileFields)});
    query.append({QStringLiteral("pageSize"), QStringLiteral("200")});
    query.append({QStringLiteral("includeItemsFromAllDrives"), QStringLiteral("true")});
    query.append({QStringLiteral("supportsAllDrives"), QStringLiteral("true")});
    if (!pageToken.isEmpty())
        query.append({QStringLiteral("pageToken"), pageToken});
    return apiUrl(QStringLiteral("/files"), query);
}

QUrl fileMetadataUrl(const QString &fileId)
{
    Params query;
    query.append({QStringLiteral("fields"), FileFields});
    query.append({QStringLiteral("supportsAllDrives"), QStringLiteral("true")});
    return apiUrl(QStringLiteral("/files/") + QString::fromLatin1(QUrl::toPercentEncoding(fileId)), query);
}

QUrl downloadUrl(const QString &fileId)
{
    Params query;
    query.append({QStringLiteral("alt"), QStringLiteral("media")});
    query.append({QStringLiteral("supportsAllDrives"), QStringLiteral("true")});
    return apiUrl(QStringLiteral("/files/") + QString::fromLatin1(QUrl::toPercentEncoding(fileId)), query);
}

QUrl findAppDataUrl(const QString &fileName)
{
    Params query;
    query.append({QStringLiteral("spaces"), QStringLiteral("appDataFolder")});
    query.append({QStringLiteral("q"),
                       QStringLiteral("name = '%1' and trashed = false").arg(escapeQueryValue(fileName))});
    query.append({QStringLiteral("fields"), QStringLiteral("files(%1)").arg(FileFields)});
    query.append({QStringLiteral("orderBy"), QStringLiteral("modifiedTime desc")});
    query.append({QStringLiteral("pageSize"), QStringLiteral("10")});
    return apiUrl(QStringLiteral("/files"), query);
}

QUrl aboutUrl()
{
    Params query;
    query.append({QStringLiteral("fields"), QStringLiteral("user(displayName,emailAddress,photoLink)")});
    return apiUrl(QStringLiteral("/about"), query);
}

QUrl createAppDataUploadUrl()
{
    Params query;
    query.append({QStringLiteral("uploadType"), QStringLiteral("multipart")});
    query.append({QStringLiteral("fields"), FileFields});
    return makeUrl(QString::fromLatin1(UploadBase) + QStringLiteral("/files"), query);
}

QUrl updateMediaUrl(const QString &fileId)
{
    Params query;
    query.append({QStringLiteral("uploadType"), QStringLiteral("media")});
    query.append({QStringLiteral("fields"), FileFields});
    return makeUrl(QString::fromLatin1(UploadBase) + QStringLiteral("/files/")
                       + QString::fromLatin1(QUrl::toPercentEncoding(fileId)),
                   query);
}

std::optional<FileListPage> parseFileList(const QByteArray &json, QString *error)
{
    const auto obj = parseObject(json, error);
    if (!obj)
        return std::nullopt;
    if (!obj->contains(QStringLiteral("files"))) {
        if (error)
            *error = QStringLiteral("Missing 'files' in response");
        return std::nullopt;
    }
    FileListPage page;
    page.nextPageToken = obj->value(QStringLiteral("nextPageToken")).toString();
    for (const auto v : obj->value(QStringLiteral("files")).toArray())
        page.files.append(fileFromJson(v.toObject()));
    return page;
}

std::optional<DriveFile> parseFile(const QByteArray &json, QString *error)
{
    const auto obj = parseObject(json, error);
    if (!obj)
        return std::nullopt;
    DriveFile f = fileFromJson(*obj);
    if (f.id.isEmpty()) {
        if (error)
            *error = QStringLiteral("Missing file id in response");
        return std::nullopt;
    }
    return f;
}

std::optional<AccountInfo> parseAbout(const QByteArray &json, QString *error)
{
    const auto obj = parseObject(json, error);
    if (!obj)
        return std::nullopt;
    const QJsonObject user = obj->value(QStringLiteral("user")).toObject();
    AccountInfo info;
    info.displayName = user.value(QStringLiteral("displayName")).toString();
    info.email = user.value(QStringLiteral("emailAddress")).toString();
    info.photoUrl = user.value(QStringLiteral("photoLink")).toString();
    return info;
}

QString parseErrorMessage(const QByteArray &json)
{
    const auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return {};
    const QJsonValue err = doc.object().value(QStringLiteral("error"));
    if (err.isObject())
        return err.toObject().value(QStringLiteral("message")).toString();
    if (err.isString()) {
        const QString desc = doc.object().value(QStringLiteral("error_description")).toString();
        return desc.isEmpty() ? err.toString() : desc;
    }
    return {};
}

QByteArray buildMultipartUpload(const QByteArray &metadataJson, const QByteArray &content,
                                const QByteArray &contentMime, QByteArray *contentType, const QByteArray &boundary)
{
    if (contentType)
        *contentType = "multipart/related; boundary=" + boundary;
    QByteArray body;
    body += "--" + boundary + "\r\n";
    body += "Content-Type: application/json; charset=UTF-8\r\n\r\n";
    body += metadataJson + "\r\n";
    body += "--" + boundary + "\r\n";
    body += "Content-Type: " + contentMime + "\r\n\r\n";
    body += content + "\r\n";
    body += "--" + boundary + "--\r\n";
    return body;
}

} // namespace yomu::drive
