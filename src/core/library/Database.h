#pragma once

#include "Types.h"

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include <optional>

namespace yomu {

/// SQLite-backed local store for the library, reading progress, bookmarks
/// and highlights. Not thread-safe: use from one thread.
class Database
{
public:
    Database();
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    /// Opens (and migrates) the database. Use ":memory:" for tests.
    bool open(const QString &path);
    void close();
    bool isOpen() const;
    QString lastError() const { return m_error; }
    int schemaVersion() const;

    // ---- Books ---------------------------------------------------------------
    bool upsertBook(const BookRecord &book);
    std::optional<BookRecord> book(const QString &key) const;
    std::optional<BookRecord> bookByDriveId(const QString &driveFileId) const;
    QList<BookRecord> books() const;
    bool removeBook(const QString &key);
    bool setLocalPath(const QString &key, const QString &path);
    /// Sets the finished flag; @p when (ms) records the change time for sync.
    bool setFinished(const QString &key, bool finished, qint64 when);
    qint64 finishedChangedAt(const QString &key) const;
    struct FinishedState {
        QString bookKey;
        bool finished = false;
        qint64 changedAt = 0;
    };
    /// Every finished-flag change ever recorded (also for books not in the library).
    QList<FinishedState> finishedStates() const;
    bool touchOpened(const QString &key, qint64 when);

    // ---- Progress ------------------------------------------------------------
    std::optional<ReadingProgress> progress(const QString &bookKey) const;
    QList<ReadingProgress> allProgress() const;
    /// Saves unconditionally.
    bool saveProgress(const ReadingProgress &progress);
    /// Saves only if @p progress is newer than what is stored. Returns true if written.
    bool mergeProgress(const ReadingProgress &progress);

    // ---- Bookmarks -----------------------------------------------------------
    QList<Bookmark> bookmarks(const QString &bookKey, bool includeDeleted = false) const;
    QList<Bookmark> allBookmarks(bool includeDeleted = true) const;
    bool saveBookmark(const Bookmark &bookmark);
    /// Marks as deleted (tombstone) so the deletion syncs.
    bool deleteBookmark(const QString &id, qint64 when);

    // ---- Highlights ----------------------------------------------------------
    QList<Highlight> highlights(const QString &bookKey, bool includeDeleted = false) const;
    QList<Highlight> allHighlights(bool includeDeleted = true) const;
    bool saveHighlight(const Highlight &highlight);
    bool deleteHighlight(const QString &id, qint64 when);

    /// Physically removes tombstones older than @p cutoff (ms since epoch).
    int purgeTombstones(qint64 cutoff);

    // ---- Key/value -----------------------------------------------------------
    QString meta(const QString &key, const QString &fallback = {}) const;
    bool setMeta(const QString &key, const QString &value);

    bool transaction();
    bool commit();
    bool rollback();

private:
    bool migrate();
    bool exec(const QString &sql);
    QSqlDatabase db() const;

    QString m_connection;
    mutable QString m_error;
};

} // namespace yomu
