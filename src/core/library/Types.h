#pragma once

#include <QJsonObject>
#include <QString>
#include <QtGlobal>

#include <optional>

namespace yomu {

/// A position inside a book. charOffset counts UTF-16 units of the visible
/// text of the spine document (stable across font/size changes);
/// progression (0..1 within the chapter) is a fallback.
struct Locator {
    int spine = 0;
    int charOffset = 0;
    double progression = 0.0;

    QJsonObject toJson() const;
    static Locator fromJson(const QJsonObject &o);
    bool operator==(const Locator &o) const;
};

struct BookRecord {
    QString key;            ///< MD5 of the EPUB file, hex lowercase
    QString title;
    QString author;
    QString language;
    QString description;
    QString driveFileId;    ///< empty for local-only books
    QString driveFileName;
    QString localPath;      ///< downloaded/imported file, empty when not on disk
    QString coverPath;      ///< extracted cover image on disk
    qint64 size = 0;
    qint64 addedAt = 0;     ///< ms since epoch
    qint64 lastOpenedAt = 0;
    qint64 driveModifiedAt = 0;
    bool finished = false;

    bool isDownloaded() const { return !localPath.isEmpty(); }
    bool operator==(const BookRecord &o) const = default;
};

struct ReadingProgress {
    QString bookKey;
    Locator locator;
    double percent = 0.0;   ///< 0..1 book-wide
    qint64 updatedAt = 0;   ///< ms since epoch (UTC)
    QString device;

    QJsonObject toJson() const;
    static ReadingProgress fromJson(const QString &bookKey, const QJsonObject &o);
    bool operator==(const ReadingProgress &o) const;
};

struct Bookmark {
    QString id;             ///< UUID
    QString bookKey;
    Locator locator;
    QString label;          ///< usually a text excerpt / chapter title
    double percent = 0.0;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
    bool deleted = false;   ///< tombstone, kept for sync

    QJsonObject toJson() const;
    static Bookmark fromJson(const QString &bookKey, const QJsonObject &o);
    bool operator==(const Bookmark &o) const;
};

struct Highlight {
    QString id;
    QString bookKey;
    int spine = 0;
    int start = 0;          ///< char offsets in chapter visible text
    int end = 0;
    QString text;
    QString color;          ///< yellow, green, blue, pink, purple
    QString note;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
    bool deleted = false;

    QJsonObject toJson() const;
    static Highlight fromJson(const QString &bookKey, const QJsonObject &o);
    bool operator==(const Highlight &o) const = default;
};

qint64 nowMs();
QString newId();

} // namespace yomu
