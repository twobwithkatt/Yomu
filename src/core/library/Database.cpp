#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace yomu {

namespace {

constexpr int SchemaVersion = 1;

/// A null QString binds as SQL NULL, which violates our NOT NULL columns.
QString nn(const QString &s) { return s.isNull() ? QStringLiteral("") : s; }

BookRecord bookFromQuery(const QSqlQuery &q)
{
    BookRecord b;
    b.key = q.value(QStringLiteral("key")).toString();
    b.title = q.value(QStringLiteral("title")).toString();
    b.author = q.value(QStringLiteral("author")).toString();
    b.language = q.value(QStringLiteral("language")).toString();
    b.description = q.value(QStringLiteral("description")).toString();
    b.driveFileId = q.value(QStringLiteral("drive_file_id")).toString();
    b.driveFileName = q.value(QStringLiteral("drive_file_name")).toString();
    b.localPath = q.value(QStringLiteral("local_path")).toString();
    b.coverPath = q.value(QStringLiteral("cover_path")).toString();
    b.size = q.value(QStringLiteral("size")).toLongLong();
    b.addedAt = q.value(QStringLiteral("added_at")).toLongLong();
    b.lastOpenedAt = q.value(QStringLiteral("last_opened_at")).toLongLong();
    b.driveModifiedAt = q.value(QStringLiteral("drive_modified_at")).toLongLong();
    b.finished = q.value(QStringLiteral("finished")).toBool();
    return b;
}

ReadingProgress progressFromQuery(const QSqlQuery &q)
{
    ReadingProgress p;
    p.bookKey = q.value(QStringLiteral("book_key")).toString();
    p.locator.spine = q.value(QStringLiteral("spine")).toInt();
    p.locator.charOffset = q.value(QStringLiteral("char_offset")).toInt();
    p.locator.progression = q.value(QStringLiteral("progression")).toDouble();
    p.percent = q.value(QStringLiteral("percent")).toDouble();
    p.updatedAt = q.value(QStringLiteral("updated_at")).toLongLong();
    p.device = q.value(QStringLiteral("device")).toString();
    return p;
}

Bookmark bookmarkFromQuery(const QSqlQuery &q)
{
    Bookmark b;
    b.id = q.value(QStringLiteral("id")).toString();
    b.bookKey = q.value(QStringLiteral("book_key")).toString();
    b.locator.spine = q.value(QStringLiteral("spine")).toInt();
    b.locator.charOffset = q.value(QStringLiteral("char_offset")).toInt();
    b.locator.progression = q.value(QStringLiteral("progression")).toDouble();
    b.label = q.value(QStringLiteral("label")).toString();
    b.percent = q.value(QStringLiteral("percent")).toDouble();
    b.createdAt = q.value(QStringLiteral("created_at")).toLongLong();
    b.updatedAt = q.value(QStringLiteral("updated_at")).toLongLong();
    b.deleted = q.value(QStringLiteral("deleted")).toBool();
    return b;
}

Highlight highlightFromQuery(const QSqlQuery &q)
{
    Highlight h;
    h.id = q.value(QStringLiteral("id")).toString();
    h.bookKey = q.value(QStringLiteral("book_key")).toString();
    h.spine = q.value(QStringLiteral("spine")).toInt();
    h.start = q.value(QStringLiteral("start_offset")).toInt();
    h.end = q.value(QStringLiteral("end_offset")).toInt();
    h.text = q.value(QStringLiteral("text")).toString();
    h.color = q.value(QStringLiteral("color")).toString();
    h.note = q.value(QStringLiteral("note")).toString();
    h.createdAt = q.value(QStringLiteral("created_at")).toLongLong();
    h.updatedAt = q.value(QStringLiteral("updated_at")).toLongLong();
    h.deleted = q.value(QStringLiteral("deleted")).toBool();
    return h;
}

} // namespace

Database::Database()
    : m_connection(QStringLiteral("yomu-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

Database::~Database() { close(); }

QSqlDatabase Database::db() const { return QSqlDatabase::database(m_connection, false); }

bool Database::open(const QString &path)
{
    close();
    auto database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    database.setDatabaseName(path);
    if (!database.open()) {
        m_error = database.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    return migrate();
}

void Database::close()
{
    if (QSqlDatabase::contains(m_connection)) {
        {
            auto database = QSqlDatabase::database(m_connection, false);
            if (database.isOpen())
                database.close();
        }
        QSqlDatabase::removeDatabase(m_connection);
    }
}

bool Database::isOpen() const { return db().isOpen(); }

bool Database::exec(const QString &sql)
{
    QSqlQuery q(db());
    if (!q.exec(sql)) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

int Database::schemaVersion() const
{
    QSqlQuery q(db());
    if (q.exec(QStringLiteral("PRAGMA user_version")) && q.next())
        return q.value(0).toInt();
    return -1;
}

bool Database::migrate()
{
    const int version = schemaVersion();
    if (version >= SchemaVersion)
        return true;
    const QStringList statements = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS books ("
                       " key TEXT PRIMARY KEY, title TEXT NOT NULL DEFAULT '', author TEXT NOT NULL DEFAULT '',"
                       " language TEXT NOT NULL DEFAULT '', description TEXT NOT NULL DEFAULT '',"
                       " drive_file_id TEXT NOT NULL DEFAULT '', drive_file_name TEXT NOT NULL DEFAULT '',"
                       " local_path TEXT NOT NULL DEFAULT '', cover_path TEXT NOT NULL DEFAULT '',"
                       " size INTEGER NOT NULL DEFAULT 0, added_at INTEGER NOT NULL DEFAULT 0,"
                       " last_opened_at INTEGER NOT NULL DEFAULT 0, drive_modified_at INTEGER NOT NULL DEFAULT 0,"
                       " finished INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS books_drive ON books(drive_file_id)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS progress ("
                       " book_key TEXT PRIMARY KEY, spine INTEGER NOT NULL, char_offset INTEGER NOT NULL,"
                       " progression REAL NOT NULL, percent REAL NOT NULL, updated_at INTEGER NOT NULL,"
                       " device TEXT NOT NULL DEFAULT '')"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS bookmarks ("
                       " id TEXT PRIMARY KEY, book_key TEXT NOT NULL, spine INTEGER NOT NULL,"
                       " char_offset INTEGER NOT NULL, progression REAL NOT NULL, label TEXT NOT NULL DEFAULT '',"
                       " percent REAL NOT NULL DEFAULT 0, created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL,"
                       " deleted INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS bookmarks_book ON bookmarks(book_key)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS highlights ("
                       " id TEXT PRIMARY KEY, book_key TEXT NOT NULL, spine INTEGER NOT NULL,"
                       " start_offset INTEGER NOT NULL, end_offset INTEGER NOT NULL, text TEXT NOT NULL DEFAULT '',"
                       " color TEXT NOT NULL DEFAULT 'yellow', note TEXT NOT NULL DEFAULT '',"
                       " created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS highlights_book ON highlights(book_key)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
        QStringLiteral("PRAGMA user_version = %1").arg(SchemaVersion),
    };
    if (!transaction())
        return false;
    for (const auto &sql : statements) {
        if (!exec(sql)) {
            rollback();
            return false;
        }
    }
    return commit();
}

bool Database::transaction() { return db().transaction(); }
bool Database::commit() { return db().commit(); }
bool Database::rollback() { return db().rollback(); }

// ---- Books -------------------------------------------------------------------

bool Database::upsertBook(const BookRecord &b)
{
    if (b.key.isEmpty()) {
        m_error = QStringLiteral("Book key is empty");
        return false;
    }
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO books (key, title, author, language, description, drive_file_id, drive_file_name, local_path,"
        " cover_path, size, added_at, last_opened_at, drive_modified_at, finished)"
        " VALUES (:key, :title, :author, :language, :description, :drive_file_id, :drive_file_name, :local_path,"
        " :cover_path, :size, :added_at, :last_opened_at, :drive_modified_at, :finished)"
        " ON CONFLICT(key) DO UPDATE SET title=excluded.title, author=excluded.author, language=excluded.language,"
        " description=excluded.description, drive_file_id=excluded.drive_file_id,"
        " drive_file_name=excluded.drive_file_name, local_path=excluded.local_path, cover_path=excluded.cover_path,"
        " size=excluded.size, added_at=excluded.added_at, last_opened_at=excluded.last_opened_at,"
        " drive_modified_at=excluded.drive_modified_at, finished=excluded.finished"));
    q.bindValue(QStringLiteral(":key"), b.key);
    q.bindValue(QStringLiteral(":title"), nn(b.title));
    q.bindValue(QStringLiteral(":author"), nn(b.author));
    q.bindValue(QStringLiteral(":language"), nn(b.language));
    q.bindValue(QStringLiteral(":description"), nn(b.description));
    q.bindValue(QStringLiteral(":drive_file_id"), nn(b.driveFileId));
    q.bindValue(QStringLiteral(":drive_file_name"), nn(b.driveFileName));
    q.bindValue(QStringLiteral(":local_path"), nn(b.localPath));
    q.bindValue(QStringLiteral(":cover_path"), nn(b.coverPath));
    q.bindValue(QStringLiteral(":size"), b.size);
    q.bindValue(QStringLiteral(":added_at"), b.addedAt);
    q.bindValue(QStringLiteral(":last_opened_at"), b.lastOpenedAt);
    q.bindValue(QStringLiteral(":drive_modified_at"), b.driveModifiedAt);
    q.bindValue(QStringLiteral(":finished"), b.finished ? 1 : 0);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

std::optional<BookRecord> Database::book(const QString &key) const
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT * FROM books WHERE key = ?"));
    q.addBindValue(nn(key));
    if (q.exec() && q.next())
        return bookFromQuery(q);
    return std::nullopt;
}

std::optional<BookRecord> Database::bookByDriveId(const QString &driveFileId) const
{
    if (driveFileId.isEmpty())
        return std::nullopt;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT * FROM books WHERE drive_file_id = ? LIMIT 1"));
    q.addBindValue(driveFileId);
    if (q.exec() && q.next())
        return bookFromQuery(q);
    return std::nullopt;
}

QList<BookRecord> Database::books() const
{
    QList<BookRecord> out;
    QSqlQuery q(db());
    if (q.exec(QStringLiteral("SELECT * FROM books ORDER BY title COLLATE NOCASE"))) {
        while (q.next())
            out.append(bookFromQuery(q));
    }
    return out;
}

bool Database::removeBook(const QString &key)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("DELETE FROM books WHERE key = ?"));
    q.addBindValue(nn(key));
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return q.numRowsAffected() > 0;
}

bool Database::setLocalPath(const QString &key, const QString &path)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE books SET local_path = ? WHERE key = ?"));
    q.addBindValue(nn(path));
    q.addBindValue(nn(key));
    return q.exec() && q.numRowsAffected() > 0;
}

bool Database::setFinished(const QString &key, bool finished, qint64 when)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE books SET finished = ? WHERE key = ?"));
    q.addBindValue(finished ? 1 : 0);
    q.addBindValue(nn(key));
    const bool ok = q.exec() && q.numRowsAffected() > 0;
    // Record the change even if the book row does not exist yet (sync may
    // deliver state for a book that has not been listed locally).
    setMeta(QStringLiteral("finished-at:") + key, QString::number(when));
    setMeta(QStringLiteral("finished:") + key, finished ? QStringLiteral("1") : QStringLiteral("0"));
    return ok;
}

qint64 Database::finishedChangedAt(const QString &key) const
{
    return meta(QStringLiteral("finished-at:") + key, QStringLiteral("0")).toLongLong();
}

bool Database::touchOpened(const QString &key, qint64 when)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE books SET last_opened_at = ? WHERE key = ?"));
    q.addBindValue(when);
    q.addBindValue(nn(key));
    return q.exec() && q.numRowsAffected() > 0;
}

QList<Database::FinishedState> Database::finishedStates() const
{
    QList<FinishedState> out;
    QSqlQuery q(db());
    if (q.exec(QStringLiteral("SELECT key, value FROM meta WHERE key LIKE 'finished-at:%' ORDER BY key"))) {
        while (q.next()) {
            FinishedState st;
            st.bookKey = q.value(0).toString().mid(int(qstrlen("finished-at:")));
            st.changedAt = q.value(1).toLongLong();
            st.finished = meta(QStringLiteral("finished:") + st.bookKey) == QLatin1String("1");
            out.append(st);
        }
    }
    return out;
}

// ---- Progress ----------------------------------------------------------------

std::optional<ReadingProgress> Database::progress(const QString &bookKey) const
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT * FROM progress WHERE book_key = ?"));
    q.addBindValue(bookKey);
    if (q.exec() && q.next())
        return progressFromQuery(q);
    return std::nullopt;
}

QList<ReadingProgress> Database::allProgress() const
{
    QList<ReadingProgress> out;
    QSqlQuery q(db());
    if (q.exec(QStringLiteral("SELECT * FROM progress ORDER BY book_key"))) {
        while (q.next())
            out.append(progressFromQuery(q));
    }
    return out;
}

bool Database::saveProgress(const ReadingProgress &p)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO progress (book_key, spine, char_offset, progression, percent, updated_at, device)"
        " VALUES (?, ?, ?, ?, ?, ?, ?) ON CONFLICT(book_key) DO UPDATE SET spine=excluded.spine,"
        " char_offset=excluded.char_offset, progression=excluded.progression, percent=excluded.percent,"
        " updated_at=excluded.updated_at, device=excluded.device"));
    q.addBindValue(nn(p.bookKey));
    q.addBindValue(p.locator.spine);
    q.addBindValue(p.locator.charOffset);
    q.addBindValue(p.locator.progression);
    q.addBindValue(p.percent);
    q.addBindValue(p.updatedAt);
    q.addBindValue(nn(p.device));
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::mergeProgress(const ReadingProgress &p)
{
    const auto existing = progress(p.bookKey);
    if (existing && existing->updatedAt >= p.updatedAt)
        return false;
    return saveProgress(p);
}

// ---- Bookmarks ---------------------------------------------------------------

QList<Bookmark> Database::bookmarks(const QString &bookKey, bool includeDeleted) const
{
    QList<Bookmark> out;
    QSqlQuery q(db());
    q.prepare(includeDeleted
                  ? QStringLiteral("SELECT * FROM bookmarks WHERE book_key = ? ORDER BY spine, char_offset")
                  : QStringLiteral("SELECT * FROM bookmarks WHERE book_key = ? AND deleted = 0 ORDER BY spine, char_offset"));
    q.addBindValue(bookKey);
    if (q.exec()) {
        while (q.next())
            out.append(bookmarkFromQuery(q));
    }
    return out;
}

QList<Bookmark> Database::allBookmarks(bool includeDeleted) const
{
    QList<Bookmark> out;
    QSqlQuery q(db());
    if (q.exec(includeDeleted ? QStringLiteral("SELECT * FROM bookmarks ORDER BY book_key, spine, char_offset")
                              : QStringLiteral("SELECT * FROM bookmarks WHERE deleted = 0 ORDER BY book_key, spine, char_offset"))) {
        while (q.next())
            out.append(bookmarkFromQuery(q));
    }
    return out;
}

bool Database::saveBookmark(const Bookmark &b)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO bookmarks (id, book_key, spine, char_offset, progression, label, percent, created_at, updated_at,"
        " deleted) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET book_key=excluded.book_key,"
        " spine=excluded.spine, char_offset=excluded.char_offset, progression=excluded.progression,"
        " label=excluded.label, percent=excluded.percent, created_at=excluded.created_at,"
        " updated_at=excluded.updated_at, deleted=excluded.deleted"));
    q.addBindValue(nn(b.id));
    q.addBindValue(nn(b.bookKey));
    q.addBindValue(b.locator.spine);
    q.addBindValue(b.locator.charOffset);
    q.addBindValue(b.locator.progression);
    q.addBindValue(nn(b.label));
    q.addBindValue(b.percent);
    q.addBindValue(b.createdAt);
    q.addBindValue(b.updatedAt);
    q.addBindValue(b.deleted ? 1 : 0);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::deleteBookmark(const QString &id, qint64 when)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE bookmarks SET deleted = 1, updated_at = ? WHERE id = ?"));
    q.addBindValue(when);
    q.addBindValue(id);
    return q.exec() && q.numRowsAffected() > 0;
}

// ---- Highlights --------------------------------------------------------------

QList<Highlight> Database::highlights(const QString &bookKey, bool includeDeleted) const
{
    QList<Highlight> out;
    QSqlQuery q(db());
    q.prepare(includeDeleted
                  ? QStringLiteral("SELECT * FROM highlights WHERE book_key = ? ORDER BY spine, start_offset")
                  : QStringLiteral("SELECT * FROM highlights WHERE book_key = ? AND deleted = 0 ORDER BY spine, start_offset"));
    q.addBindValue(bookKey);
    if (q.exec()) {
        while (q.next())
            out.append(highlightFromQuery(q));
    }
    return out;
}

QList<Highlight> Database::allHighlights(bool includeDeleted) const
{
    QList<Highlight> out;
    QSqlQuery q(db());
    if (q.exec(includeDeleted ? QStringLiteral("SELECT * FROM highlights ORDER BY book_key, spine, start_offset")
                              : QStringLiteral("SELECT * FROM highlights WHERE deleted = 0 ORDER BY book_key, spine, start_offset"))) {
        while (q.next())
            out.append(highlightFromQuery(q));
    }
    return out;
}

bool Database::saveHighlight(const Highlight &h)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO highlights (id, book_key, spine, start_offset, end_offset, text, color, note, created_at,"
        " updated_at, deleted) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET"
        " book_key=excluded.book_key, spine=excluded.spine, start_offset=excluded.start_offset,"
        " end_offset=excluded.end_offset, text=excluded.text, color=excluded.color, note=excluded.note,"
        " created_at=excluded.created_at, updated_at=excluded.updated_at, deleted=excluded.deleted"));
    q.addBindValue(nn(h.id));
    q.addBindValue(nn(h.bookKey));
    q.addBindValue(h.spine);
    q.addBindValue(h.start);
    q.addBindValue(h.end);
    q.addBindValue(nn(h.text));
    q.addBindValue(nn(h.color));
    q.addBindValue(nn(h.note));
    q.addBindValue(h.createdAt);
    q.addBindValue(h.updatedAt);
    q.addBindValue(h.deleted ? 1 : 0);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::deleteHighlight(const QString &id, qint64 when)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE highlights SET deleted = 1, updated_at = ? WHERE id = ?"));
    q.addBindValue(when);
    q.addBindValue(id);
    return q.exec() && q.numRowsAffected() > 0;
}

int Database::purgeTombstones(qint64 cutoff)
{
    int removed = 0;
    for (const QString &table : {QStringLiteral("bookmarks"), QStringLiteral("highlights")}) {
        QSqlQuery q(db());
        q.prepare(QStringLiteral("DELETE FROM %1 WHERE deleted = 1 AND updated_at < ?").arg(table));
        q.addBindValue(cutoff);
        if (q.exec())
            removed += q.numRowsAffected();
    }
    return removed;
}

// ---- Meta --------------------------------------------------------------------

QString Database::meta(const QString &key, const QString &fallback) const
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT value FROM meta WHERE key = ?"));
    q.addBindValue(nn(key));
    if (q.exec() && q.next())
        return q.value(0).toString();
    return fallback;
}

bool Database::setMeta(const QString &key, const QString &value)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("INSERT INTO meta (key, value) VALUES (?, ?)"
                             " ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    q.addBindValue(nn(key));
    q.addBindValue(nn(value));
    return q.exec();
}

} // namespace yomu
