#include "SyncDocument.h"

#include "library/Database.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace yomu {

namespace {

bool newerProgress(const ReadingProgress &a, const ReadingProgress &b)
{
    if (a.updatedAt != b.updatedAt)
        return a.updatedAt > b.updatedAt;
    if (!qFuzzyCompare(1.0 + a.percent, 1.0 + b.percent))
        return a.percent > b.percent;
    return a.device > b.device;
}

template<typename T>
const T &pickItem(const T &a, const T &b)
{
    if (a.updatedAt != b.updatedAt)
        return a.updatedAt > b.updatedAt ? a : b;
    if (a.deleted != b.deleted)
        return a.deleted ? a : b;
    // Same timestamp, conflicting content: pick by canonical serialization so
    // merge(a, b) == merge(b, a) on every device.
    const QByteArray ja = QJsonDocument(a.toJson()).toJson(QJsonDocument::Compact);
    const QByteArray jb = QJsonDocument(b.toJson()).toJson(QJsonDocument::Compact);
    return ja >= jb ? a : b;
}

template<typename T>
QMap<QString, T> mergeItems(const QMap<QString, T> &a, const QMap<QString, T> &b)
{
    QMap<QString, T> out = a;
    for (auto it = b.cbegin(); it != b.cend(); ++it) {
        const auto existing = out.constFind(it.key());
        if (existing == out.cend())
            out.insert(it.key(), it.value());
        else
            out.insert(it.key(), pickItem(existing.value(), it.value()));
    }
    return out;
}

} // namespace

bool BookSyncState::operator==(const BookSyncState &o) const
{
    return progress == o.progress && bookmarks == o.bookmarks && highlights == o.highlights && finished == o.finished
        && finishedUpdatedAt == o.finishedUpdatedAt;
}

bool BookSyncState::isEmpty() const
{
    return !progress && bookmarks.isEmpty() && highlights.isEmpty() && finishedUpdatedAt == 0;
}

QByteArray SyncDocument::toJson() const
{
    QJsonObject booksObj;
    for (auto it = books.cbegin(); it != books.cend(); ++it) {
        const BookSyncState &s = it.value();
        QJsonObject o;
        if (s.progress)
            o.insert(QStringLiteral("progress"), s.progress->toJson());
        QJsonArray bms;
        for (const auto &b : s.bookmarks)
            bms.append(b.toJson());
        if (!bms.isEmpty())
            o.insert(QStringLiteral("bookmarks"), bms);
        QJsonArray hls;
        for (const auto &h : s.highlights)
            hls.append(h.toJson());
        if (!hls.isEmpty())
            o.insert(QStringLiteral("highlights"), hls);
        if (s.finishedUpdatedAt > 0) {
            o.insert(QStringLiteral("finished"), s.finished);
            o.insert(QStringLiteral("finishedUpdatedAt"), double(s.finishedUpdatedAt));
        }
        booksObj.insert(it.key(), o);
    }
    QJsonObject root{{QStringLiteral("format"), QStringLiteral("yomu-sync")},
                     {QStringLiteral("version"), FormatVersion},
                     {QStringLiteral("books"), booksObj}};
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

std::optional<SyncDocument> SyncDocument::fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = pe.error != QJsonParseError::NoError ? pe.errorString() : QStringLiteral("Root is not an object");
        return std::nullopt;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != QLatin1String("yomu-sync")) {
        if (error)
            *error = QStringLiteral("Not a Yomu sync document");
        return std::nullopt;
    }
    if (root.value(QStringLiteral("version")).toInt() > FormatVersion) {
        if (error)
            *error = QStringLiteral("Sync document was written by a newer version of Yomu");
        return std::nullopt;
    }
    SyncDocument out;
    const QJsonObject booksObj = root.value(QStringLiteral("books")).toObject();
    for (auto it = booksObj.begin(); it != booksObj.end(); ++it) {
        const QString key = it.key();
        const QJsonObject o = it.value().toObject();
        BookSyncState s;
        if (o.contains(QStringLiteral("progress")))
            s.progress = ReadingProgress::fromJson(key, o.value(QStringLiteral("progress")).toObject());
        for (const auto v : o.value(QStringLiteral("bookmarks")).toArray()) {
            const Bookmark b = Bookmark::fromJson(key, v.toObject());
            if (!b.id.isEmpty())
                s.bookmarks.insert(b.id, b);
        }
        for (const auto v : o.value(QStringLiteral("highlights")).toArray()) {
            const Highlight h = Highlight::fromJson(key, v.toObject());
            if (!h.id.isEmpty())
                s.highlights.insert(h.id, h);
        }
        s.finished = o.value(QStringLiteral("finished")).toBool();
        s.finishedUpdatedAt = qint64(o.value(QStringLiteral("finishedUpdatedAt")).toDouble());
        out.books.insert(key, s);
    }
    return out;
}

SyncDocument SyncDocument::merge(const SyncDocument &a, const SyncDocument &b)
{
    SyncDocument out;
    QSet<QString> keys;
    for (auto it = a.books.cbegin(); it != a.books.cend(); ++it)
        keys.insert(it.key());
    for (auto it = b.books.cbegin(); it != b.books.cend(); ++it)
        keys.insert(it.key());

    for (const QString &key : keys) {
        const BookSyncState sa = a.books.value(key);
        const BookSyncState sb = b.books.value(key);
        BookSyncState m;
        if (sa.progress && sb.progress)
            m.progress = newerProgress(*sa.progress, *sb.progress) ? sa.progress : sb.progress;
        else
            m.progress = sa.progress ? sa.progress : sb.progress;
        m.bookmarks = mergeItems(sa.bookmarks, sb.bookmarks);
        m.highlights = mergeItems(sa.highlights, sb.highlights);
        if (sa.finishedUpdatedAt > sb.finishedUpdatedAt
            || (sa.finishedUpdatedAt == sb.finishedUpdatedAt && sa.finished)) {
            m.finished = sa.finished;
            m.finishedUpdatedAt = sa.finishedUpdatedAt;
        } else {
            m.finished = sb.finished;
            m.finishedUpdatedAt = sb.finishedUpdatedAt;
        }
        if (!m.isEmpty())
            out.books.insert(key, m);
    }
    return out;
}

void SyncDocument::purgeTombstones(qint64 cutoff)
{
    for (auto it = books.begin(); it != books.end(); ++it) {
        auto &s = it.value();
        for (auto b = s.bookmarks.begin(); b != s.bookmarks.end();) {
            if (b->deleted && b->updatedAt < cutoff)
                b = s.bookmarks.erase(b);
            else
                ++b;
        }
        for (auto h = s.highlights.begin(); h != s.highlights.end();) {
            if (h->deleted && h->updatedAt < cutoff)
                h = s.highlights.erase(h);
            else
                ++h;
        }
    }
    for (auto it = books.begin(); it != books.end();) {
        if (it->isEmpty())
            it = books.erase(it);
        else
            ++it;
    }
}

SyncDocument snapshotFromDatabase(const Database &db)
{
    SyncDocument doc;
    for (const auto &p : db.allProgress())
        doc.books[p.bookKey].progress = p;
    for (const auto &b : db.allBookmarks(true))
        doc.books[b.bookKey].bookmarks.insert(b.id, b);
    for (const auto &h : db.allHighlights(true))
        doc.books[h.bookKey].highlights.insert(h.id, h);
    for (const auto &st : db.finishedStates()) {
        if (st.changedAt > 0) {
            doc.books[st.bookKey].finished = st.finished;
            doc.books[st.bookKey].finishedUpdatedAt = st.changedAt;
        }
    }
    return doc;
}

int applyToDatabase(const SyncDocument &doc, Database &db)
{
    int changed = 0;
    db.transaction();
    for (auto it = doc.books.cbegin(); it != doc.books.cend(); ++it) {
        const QString &key = it.key();
        const BookSyncState &s = it.value();
        if (s.progress && db.mergeProgress(*s.progress))
            ++changed;

        QMap<QString, Bookmark> localBookmarks;
        for (const auto &b : db.bookmarks(key, true))
            localBookmarks.insert(b.id, b);
        for (const auto &b : s.bookmarks) {
            const auto local = localBookmarks.constFind(b.id);
            if (local == localBookmarks.cend() || (!(local.value() == b) && pickItem(local.value(), b) == b)) {
                db.saveBookmark(b);
                ++changed;
            }
        }

        QMap<QString, Highlight> localHighlights;
        for (const auto &h : db.highlights(key, true))
            localHighlights.insert(h.id, h);
        for (const auto &h : s.highlights) {
            const auto local = localHighlights.constFind(h.id);
            if (local == localHighlights.cend() || (!(local.value() == h) && pickItem(local.value(), h) == h)) {
                db.saveHighlight(h);
                ++changed;
            }
        }

        if (s.finishedUpdatedAt > 0) {
            if (s.finishedUpdatedAt > db.finishedChangedAt(key)) {
                db.setFinished(key, s.finished, s.finishedUpdatedAt);
                ++changed;
            }
        }
    }
    db.commit();
    return changed;
}

} // namespace yomu
