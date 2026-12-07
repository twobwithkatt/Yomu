#include "LibraryService.h"

#include "AppSettings.h"
#include "drive/DriveClient.h"
#include "epub/EpubBook.h"
#include "library/Database.h"
#include "util/FileHash.h"

#include <QBuffer>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QPainter>

namespace yomu {

namespace {

QString titleFromFileName(const QString &name)
{
    QString t = QFileInfo(name).completeBaseName();
    t.replace(QLatin1Char('_'), QLatin1Char(' '));
    return t.simplified();
}

} // namespace

LibraryService::LibraryService(Database *db, AppSettings *settings, drive::DriveClient *drive, const QString &dataDir,
                               QObject *parent)
    : QObject(parent)
    , m_db(db)
    , m_settings(settings)
    , m_drive(drive)
    , m_dataDir(dataDir)
    , m_model(new LibraryModel(this))
{
    QDir().mkpath(booksDir());
    QDir().mkpath(coversDir());
    m_model->reload(*m_db);
}

QString LibraryService::booksDir() const { return m_dataDir + QStringLiteral("/books"); }
QString LibraryService::coversDir() const { return m_dataDir + QStringLiteral("/covers"); }

void LibraryService::setError(const QString &message)
{
    m_lastError = message;
    Q_EMIT lastErrorChanged();
    if (!message.isEmpty())
        Q_EMIT errorOccurred(message);
}

void LibraryService::setRefreshing(bool r)
{
    if (m_refreshing == r)
        return;
    m_refreshing = r;
    Q_EMIT refreshingChanged();
}

void LibraryService::reload()
{
    m_model->reload(*m_db);
    Q_EMIT libraryChanged();
}

void LibraryService::refreshBook(const QString &key) { m_model->refreshBook(*m_db, key); }

QString LibraryService::saveCover(const QString &key, const QByteArray &imageData) const
{
    QBuffer buffer;
    buffer.setData(imageData);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    // Covers are shown at most ~300px wide (x2 for HiDPI).
    constexpr int maxHeight = 900;
    if (size.isValid() && size.height() > maxHeight)
        reader.setScaledSize(size.scaled(QSize(size.width(), maxHeight), Qt::KeepAspectRatio));
    QImage image = reader.read();
    if (image.isNull())
        return {};
    const QString path = coversDir() + QLatin1Char('/') + key + QStringLiteral(".jpg");
    if (image.hasAlphaChannel()) {
        QImage flat(image.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter p(&flat);
        p.drawImage(0, 0, image);
        p.end();
        image = flat;
    }
    return image.save(path, "JPG", 88) ? path : QString();
}

void LibraryService::applyMetadata(BookRecord &record, const EpubBook &book) const
{
    const auto &meta = book.metadata();
    if (!meta.title.isEmpty())
        record.title = meta.title;
    record.author = meta.authors.join(QStringLiteral(", "));
    record.language = meta.language;
    record.description = meta.description;
    if (const auto cover = book.coverImage()) {
        const QString path = saveCover(record.key, *cover);
        if (!path.isEmpty())
            record.coverPath = path;
    }
}

int LibraryService::importUrls(const QList<QUrl> &urls)
{
    int imported = 0;
    for (const QUrl &url : urls) {
        const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
        QFileInfo info(path);
        if (info.isDir()) {
            QDirIterator it(path, {QStringLiteral("*.epub")}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                if (!importFile(it.next()).isEmpty())
                    ++imported;
            }
        } else if (!importFile(path).isEmpty()) {
            ++imported;
        }
    }
    if (imported > 0)
        Q_EMIT libraryChanged();
    return imported;
}

QString LibraryService::importFile(const QString &path)
{
    const QString key = md5OfFile(path);
    if (key.isEmpty()) {
        setError(tr("Cannot read %1").arg(QFileInfo(path).fileName()));
        return {};
    }
    EpubBook book;
    if (!book.open(path)) {
        setError(tr("%1 is not a valid EPUB file: %2").arg(QFileInfo(path).fileName(), book.errorString()));
        return {};
    }
    const QString dest = booksDir() + QLatin1Char('/') + key + QStringLiteral(".epub");
    if (!QFile::exists(dest) && !QFile::copy(path, dest)) {
        setError(tr("Cannot copy %1 into the library").arg(QFileInfo(path).fileName()));
        return {};
    }
    BookRecord record = m_db->book(key).value_or(BookRecord());
    const bool isNew = record.key.isEmpty();
    record.key = key;
    if (isNew) {
        record.addedAt = nowMs();
        record.title = titleFromFileName(path);
        record.finished = m_db->meta(QStringLiteral("finished:") + key) == QLatin1String("1");
    }
    record.localPath = dest;
    record.size = QFileInfo(dest).size();
    applyMetadata(record, book);
    if (!m_db->upsertBook(record)) {
        setError(m_db->lastError());
        return {};
    }
    m_model->refreshBook(*m_db, key);
    Q_EMIT bookImported(key, record.title);
    return key;
}

void LibraryService::refreshDrive()
{
    const QString folder = m_settings->driveFolderId();
    if (folder.isEmpty() || !m_drive || m_refreshing)
        return;
    setRefreshing(true);
    m_drive->listEpubs(folder, [this](drive::Result<QList<drive::DriveFile>> r) {
        setRefreshing(false);
        if (!r.ok) {
            setError(tr("Could not list the Google Drive folder: %1").arg(r.error));
            return;
        }
        applyDriveListing(r.value);
    });
}

void LibraryService::applyDriveListing(const QList<drive::DriveFile> &files)
{
    QSet<QString> seenKeys;
    int added = 0;
    int removed = 0;
    m_db->transaction();
    for (const auto &f : files) {
        const QString key = f.md5.isEmpty() ? QStringLiteral("drive-") + f.id : f.md5;
        if (seenKeys.contains(key))
            continue; // duplicate upload of the same file
        seenKeys.insert(key);
        BookRecord record = m_db->book(key).value_or(BookRecord());
        if (record.key.isEmpty()) {
            record.key = key;
            record.title = titleFromFileName(f.name);
            record.addedAt = nowMs();
            record.finished = m_db->meta(QStringLiteral("finished:") + key) == QLatin1String("1");
            ++added;
        }
        record.driveFileId = f.id;
        record.driveFileName = f.name;
        record.driveModifiedAt = f.modifiedAt;
        if (record.size == 0 || !record.isDownloaded())
            record.size = f.size;
        m_db->upsertBook(record);
    }
    // Books that disappeared from the folder.
    for (const auto &book : m_db->books()) {
        if (book.driveFileId.isEmpty() || seenKeys.contains(book.key))
            continue;
        if (book.isDownloaded()) {
            BookRecord kept = book;
            kept.driveFileId.clear(); // keep reading it as a local book
            m_db->upsertBook(kept);
        } else {
            m_db->removeBook(book.key);
            if (!book.coverPath.isEmpty())
                QFile::remove(book.coverPath);
            ++removed;
        }
    }
    m_db->commit();
    reload();
    Q_EMIT driveRefreshed(added, removed);

    if (m_settings->autoDownload()) {
        for (const auto &book : m_db->books()) {
            if (!book.isDownloaded() && !book.driveFileId.isEmpty())
                download(book.key);
        }
    }
}

void LibraryService::download(const QString &key)
{
    const auto record = m_db->book(key);
    if (!record || record->driveFileId.isEmpty() || !m_drive || m_downloading.contains(key))
        return;
    if (record->isDownloaded() && QFile::exists(record->localPath)) {
        Q_EMIT bookDownloaded(key);
        return;
    }
    m_downloading.insert(key);
    Q_EMIT activeDownloadsChanged();
    m_model->setDownloadState(key, true, 0.0);
    const QString dest = booksDir() + QLatin1Char('/') + key + QStringLiteral(".epub");
    m_drive->download(
        record->driveFileId, dest,
        [this, key, dest](drive::Result<QString> r) {
            m_downloading.remove(key);
            Q_EMIT activeDownloadsChanged();
            m_model->setDownloadState(key, false, 0.0);
            if (!r.ok) {
                setError(tr("Download failed: %1").arg(r.error));
                return;
            }
            auto rec = m_db->book(key);
            if (!rec) {
                QFile::remove(dest); // removed while downloading
                return;
            }
            EpubBook book;
            if (!book.open(dest)) {
                QFile::remove(dest);
                setError(tr("%1 is not a valid EPUB file: %2").arg(rec->driveFileName, book.errorString()));
                return;
            }
            rec->localPath = dest;
            rec->size = QFileInfo(dest).size();
            applyMetadata(*rec, book);
            m_db->upsertBook(*rec);
            m_model->refreshBook(*m_db, key);
            Q_EMIT bookDownloaded(key);
        },
        [this, key](qint64 received, qint64 total) {
            if (total > 0)
                m_model->setDownloadState(key, true, double(received) / double(total));
        });
}

void LibraryService::removeDownload(const QString &key)
{
    auto rec = m_db->book(key);
    if (!rec)
        return;
    if (rec->driveFileId.isEmpty()) {
        removeBook(key);
        return;
    }
    if (!rec->localPath.isEmpty())
        QFile::remove(rec->localPath);
    m_db->setLocalPath(key, QString());
    m_model->refreshBook(*m_db, key);
}

void LibraryService::removeBook(const QString &key)
{
    const auto rec = m_db->book(key);
    if (!rec)
        return;
    if (!rec->localPath.isEmpty() && rec->localPath.startsWith(booksDir()))
        QFile::remove(rec->localPath);
    if (!rec->coverPath.isEmpty())
        QFile::remove(rec->coverPath);
    m_db->removeBook(key);
    m_model->refreshBook(*m_db, key);
    Q_EMIT libraryChanged();
}

void LibraryService::setFinished(const QString &key, bool finished)
{
    m_db->setFinished(key, finished, nowMs());
    m_model->refreshBook(*m_db, key);
    Q_EMIT libraryChanged();
}

void LibraryService::markOpened(const QString &key)
{
    m_db->touchOpened(key, nowMs());
    m_model->refreshBook(*m_db, key);
}

QString LibraryService::localPath(const QString &key) const
{
    const auto rec = m_db->book(key);
    if (!rec || rec->localPath.isEmpty() || !QFile::exists(rec->localPath))
        return {};
    return rec->localPath;
}

qint64 LibraryService::storageUsed() const
{
    qint64 total = 0;
    for (const QString &dir : {booksDir(), coversDir()}) {
        QDirIterator it(dir, QDir::Files);
        while (it.hasNext()) {
            it.next();
            total += it.fileInfo().size();
        }
    }
    return total;
}

} // namespace yomu
