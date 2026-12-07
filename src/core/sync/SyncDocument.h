#pragma once

#include "library/Types.h"

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>

#include <optional>

namespace yomu {

class Database;

struct BookSyncState {
    std::optional<ReadingProgress> progress;
    QMap<QString, Bookmark> bookmarks;   ///< by id
    QMap<QString, Highlight> highlights; ///< by id
    bool finished = false;
    qint64 finishedUpdatedAt = 0;

    bool operator==(const BookSyncState &o) const;
    bool isEmpty() const;
};

/// The JSON document stored in Google Drive's appDataFolder. One document
/// holds the state for every book, keyed by the book's content MD5.
struct SyncDocument {
    static constexpr int FormatVersion = 1;
    static QString fileName() { return QStringLiteral("yomu-sync.json"); }

    QMap<QString, BookSyncState> books;

    QByteArray toJson() const;
    static std::optional<SyncDocument> fromJson(const QByteArray &json, QString *error = nullptr);

    /// Conflict-free merge:
    ///  * progress — newest updatedAt wins (ties: higher percent, then device name);
    ///  * bookmarks/highlights — union by id, newest updatedAt wins, tombstones win ties;
    ///  * finished flag — newest change wins.
    static SyncDocument merge(const SyncDocument &a, const SyncDocument &b);

    /// Drops tombstones last changed before @p cutoff (ms since epoch).
    void purgeTombstones(qint64 cutoff);

    bool operator==(const SyncDocument &o) const { return books == o.books; }
    bool operator!=(const SyncDocument &o) const { return !(*this == o); }
};

/// Snapshot local DB state into a sync document.
SyncDocument snapshotFromDatabase(const Database &db);
/// Write a (merged) document into the DB. Returns number of changed rows.
int applyToDatabase(const SyncDocument &doc, Database &db);

} // namespace yomu
