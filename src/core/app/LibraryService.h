#pragma once

#include "LibraryModel.h"
#include "drive/DriveApi.h"

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QUrl>

namespace yomu {

class AppSettings;
class Database;
class EpubBook;
namespace drive {
class DriveClient;
}

/// Owns the library: local imports, the Google Drive folder listing,
/// downloads, metadata/cover extraction.
class LibraryService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(yomu::LibraryModel *model READ model CONSTANT)
    Q_PROPERTY(bool refreshing READ refreshing NOTIFY refreshingChanged)
    Q_PROPERTY(int activeDownloads READ activeDownloads NOTIFY activeDownloadsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    LibraryService(Database *db, AppSettings *settings, drive::DriveClient *drive, const QString &dataDir,
                   QObject *parent = nullptr);

    LibraryModel *model() const { return m_model; }
    Database *database() const { return m_db; }
    QString dataDir() const { return m_dataDir; }
    bool refreshing() const { return m_refreshing; }
    int activeDownloads() const { return int(m_downloading.size()); }
    QString lastError() const { return m_lastError; }

    /// Imports local .epub files (copied into the library). Returns imported count.
    Q_INVOKABLE int importUrls(const QList<QUrl> &urls);
    /// Imports one file; returns the book key or an empty string (see lastError).
    QString importFile(const QString &path);

    /// Re-lists the configured Drive folder.
    Q_INVOKABLE void refreshDrive();
    /// Applies a Drive listing to the library (public for tests).
    void applyDriveListing(const QList<drive::DriveFile> &files);

    Q_INVOKABLE void download(const QString &key);
    Q_INVOKABLE bool isDownloading(const QString &key) const { return m_downloading.contains(key); }
    /// Deletes the downloaded copy (Drive books) or the whole book (local-only books).
    Q_INVOKABLE void removeDownload(const QString &key);
    Q_INVOKABLE void removeBook(const QString &key);
    Q_INVOKABLE void setFinished(const QString &key, bool finished);
    Q_INVOKABLE void markOpened(const QString &key);
    Q_INVOKABLE QString localPath(const QString &key) const;
    Q_INVOKABLE void reload();
    /// Refresh one row (e.g. after reading progress changed).
    Q_INVOKABLE void refreshBook(const QString &key);
    /// Total bytes used by downloaded books and covers.
    Q_INVOKABLE qint64 storageUsed() const;

    QString booksDir() const;
    QString coversDir() const;

    /// Fills title/author/... from the EPUB and extracts its cover. Public for tests.
    void applyMetadata(BookRecord &record, const EpubBook &book) const;

Q_SIGNALS:
    void refreshingChanged();
    void activeDownloadsChanged();
    void lastErrorChanged();
    void errorOccurred(const QString &message);
    void bookDownloaded(const QString &key);
    void bookImported(const QString &key, const QString &title);
    void driveRefreshed(int added, int removed);
    void libraryChanged();

private:
    void setError(const QString &message);
    void setRefreshing(bool r);
    QString saveCover(const QString &key, const QByteArray &imageData) const;

    Database *m_db;
    AppSettings *m_settings;
    QPointer<drive::DriveClient> m_drive;
    QString m_dataDir;
    LibraryModel *m_model;
    bool m_refreshing = false;
    QSet<QString> m_downloading;
    QString m_lastError;
};

} // namespace yomu
