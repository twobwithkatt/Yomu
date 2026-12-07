#include "DriveClient.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>

namespace yomu::drive {

DriveClient::DriveClient(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , m_nam(nam)
{
}

QNetworkRequest DriveClient::request(const QUrl &url) const
{
    QNetworkRequest req(url);
    req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    req.setRawHeader("Accept", "application/json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(60000);
    return req;
}

void DriveClient::track(QNetworkReply *reply)
{
    if (m_pending++ == 0)
        Q_EMIT busyChanged(true);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (--m_pending == 0)
            Q_EMIT busyChanged(false);
    });
}

template<typename T>
bool DriveClient::checkReply(QNetworkReply *reply, Result<T> &result)
{
    result.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError && result.httpStatus >= 200 && result.httpStatus < 300)
        return true;
    const QByteArray body = reply->readAll();
    QString message = parseErrorMessage(body);
    if (message.isEmpty())
        message = reply->errorString();
    result.ok = false;
    result.error = message;
    if (result.httpStatus == 401)
        Q_EMIT unauthorized();
    return false;
}

void DriveClient::about(std::function<void(Result<AccountInfo>)> done)
{
    auto *reply = m_nam->get(request(aboutUrl()));
    track(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        Result<AccountInfo> r;
        if (checkReply(reply, r)) {
            if (auto info = parseAbout(reply->readAll(), &r.error)) {
                r.ok = true;
                r.value = *info;
            }
        }
        done(r);
    });
}

void DriveClient::listFolders(const QString &nameFilter, std::function<void(Result<QList<DriveFile>>)> done)
{
    auto *reply = m_nam->get(request(listFoldersUrl(nameFilter)));
    track(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        Result<QList<DriveFile>> r;
        if (checkReply(reply, r)) {
            if (auto page = parseFileList(reply->readAll(), &r.error)) {
                r.ok = true;
                r.value = page->files;
            }
        }
        done(r);
    });
}

void DriveClient::listEpubs(const QString &folderId, std::function<void(Result<QList<DriveFile>>)> done)
{
    listEpubsPage(folderId, QString(), {}, std::move(done));
}

void DriveClient::listEpubsPage(const QString &folderId, const QString &pageToken, QList<DriveFile> acc,
                                std::function<void(Result<QList<DriveFile>>)> done)
{
    auto *reply = m_nam->get(request(listEpubsUrl(folderId, pageToken)));
    track(reply);
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, folderId, acc = std::move(acc), done = std::move(done)]() mutable {
                Result<QList<DriveFile>> r;
                if (!checkReply(reply, r)) {
                    done(r);
                    return;
                }
                const auto page = parseFileList(reply->readAll(), &r.error);
                if (!page) {
                    done(r);
                    return;
                }
                for (const auto &f : page->files) {
                    if (f.isEpub() && !f.isFolder())
                        acc.append(f);
                }
                if (!page->nextPageToken.isEmpty()) {
                    listEpubsPage(folderId, page->nextPageToken, std::move(acc), std::move(done));
                    return;
                }
                r.ok = true;
                r.value = acc;
                done(r);
            });
}

void DriveClient::fileMetadata(const QString &fileId, std::function<void(Result<DriveFile>)> done)
{
    auto *reply = m_nam->get(request(fileMetadataUrl(fileId)));
    track(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        Result<DriveFile> r;
        if (checkReply(reply, r)) {
            if (auto f = parseFile(reply->readAll(), &r.error)) {
                r.ok = true;
                r.value = *f;
            }
        }
        done(r);
    });
}

void DriveClient::download(const QString &fileId, const QString &destPath, std::function<void(Result<QString>)> done,
                           std::function<void(qint64, qint64)> progress)
{
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    auto file = std::make_shared<QSaveFile>(destPath);
    if (!file->open(QIODevice::WriteOnly)) {
        Result<QString> r;
        r.error = file->errorString();
        done(r);
        return;
    }
    auto *reply = m_nam->get(request(downloadUrl(fileId)));
    track(reply);
    connect(reply, &QNetworkReply::readyRead, this, [reply, file] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 200 && status < 300)
            file->write(reply->readAll());
    });
    if (progress)
        connect(reply, &QNetworkReply::downloadProgress, this, progress);
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, destPath, done = std::move(done)] {
        Result<QString> r;
        if (!checkReply(reply, r)) {
            file->cancelWriting();
            done(r);
            return;
        }
        file->write(reply->readAll());
        if (!file->commit()) {
            r.error = file->errorString();
            done(r);
            return;
        }
        r.ok = true;
        r.value = destPath;
        done(r);
    });
}

void DriveClient::readAppData(const QString &fileName, std::function<void(Result<AppDataFile>)> done)
{
    auto *reply = m_nam->get(request(findAppDataUrl(fileName)));
    track(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        Result<AppDataFile> r;
        if (!checkReply(reply, r)) {
            done(r);
            return;
        }
        const auto page = parseFileList(reply->readAll(), &r.error);
        if (!page) {
            done(r);
            return;
        }
        if (page->files.isEmpty()) {
            r.ok = true; // not created yet
            done(r);
            return;
        }
        const DriveFile file = page->files.first();
        auto *content = m_nam->get(request(downloadUrl(file.id)));
        track(content);
        connect(content, &QNetworkReply::finished, this, [this, content, file, done] {
            Result<AppDataFile> r2;
            if (checkReply(content, r2)) {
                r2.ok = true;
                r2.value.file = file;
                r2.value.content = content->readAll();
            }
            done(r2);
        });
    });
}

void DriveClient::writeAppData(const QString &fileName, const QString &existingId, const QByteArray &content,
                               std::function<void(Result<DriveFile>)> done)
{
    QNetworkReply *reply = nullptr;
    if (existingId.isEmpty()) {
        const QJsonObject meta{{QStringLiteral("name"), fileName},
                               {QStringLiteral("parents"), QJsonArray{QStringLiteral("appDataFolder")}},
                               {QStringLiteral("mimeType"), QStringLiteral("application/json")}};
        QByteArray contentType;
        const QByteArray body = buildMultipartUpload(QJsonDocument(meta).toJson(QJsonDocument::Compact), content,
                                                     "application/json", &contentType);
        QNetworkRequest req = request(createAppDataUploadUrl());
        req.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
        reply = m_nam->post(req, body);
    } else {
        QNetworkRequest req = request(updateMediaUrl(existingId));
        req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
        reply = m_nam->sendCustomRequest(req, "PATCH", content);
    }
    track(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        Result<DriveFile> r;
        if (checkReply(reply, r)) {
            if (auto f = parseFile(reply->readAll(), &r.error)) {
                r.ok = true;
                r.value = *f;
            }
        }
        done(r);
    });
}

} // namespace yomu::drive
