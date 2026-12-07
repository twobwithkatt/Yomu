#pragma once

#include "util/ZipArchive.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace yomu {

struct ManifestItem {
    QString id;
    QString path;      ///< full path inside the archive (decoded)
    QString mediaType;
    QString properties;
};

struct SpineItem {
    QString idref;
    QString path;
    bool linear = true;
};

struct TocEntry {
    QString title;
    QString path;      ///< document path (no fragment)
    QString fragment;
    int spineIndex = -1;
    int depth = 0;
};

struct EpubMetadata {
    QString title;
    QStringList authors;
    QString language;
    QString identifier;
    QString publisher;
    QString description;
    QString date;
    QString coverPath; ///< archive path of cover image, may be empty
};

/// Parsed EPUB 2/3 container. Owns the underlying ZIP.
class EpubBook
{
public:
    EpubBook();
    ~EpubBook();

    bool open(const QString &filePath);
    bool openData(const QByteArray &data);
    bool isOpen() const { return m_open; }
    QString errorString() const { return m_error; }
    QString filePath() const { return m_filePath; }

    const EpubMetadata &metadata() const { return m_meta; }
    const QList<ManifestItem> &manifest() const { return m_manifest; }
    const QList<SpineItem> &spine() const { return m_spine; }
    /// Flattened table of contents (depth-first), each entry with its depth.
    const QList<TocEntry> &toc() const { return m_toc; }
    QString opfPath() const { return m_opfPath; }

    std::optional<QByteArray> readFile(const QString &archivePath) const;
    bool contains(const QString &archivePath) const;
    QString mediaType(const QString &archivePath) const;

    /// Spine index of a document path (fragment ignored), -1 if not in spine.
    int spineIndexOf(const QString &path) const;
    /// Title of the TOC entry best describing a spine item (falls back to "").
    QString chapterTitle(int spineIndex) const;
    std::optional<QByteArray> coverImage() const;

    /// Total length (UTF-16 units of visible text) of each spine document.
    /// Computed lazily and cached; used for book-wide progress.
    const QList<int> &chapterLengths() const;
    /// Book-wide fraction [0,1] for a position inside a chapter.
    double fractionFor(int spineIndex, int charOffset) const;
    /// Inverse of fractionFor: spine index + offset for a book fraction.
    QPair<int, int> positionFor(double fraction) const;

private:
    bool parseContainer();
    bool parseOpf();
    void parseNav(const QString &navPath);
    void parseNcx(const QString &ncxPath);
    void buildFallbackToc();
    void resolveTocSpine();
    bool fail(const QString &message);

    ZipArchive m_zip;
    bool m_open = false;
    QString m_error;
    QString m_filePath;
    QString m_opfPath;
    EpubMetadata m_meta;
    QList<ManifestItem> m_manifest;
    QHash<QString, int> m_manifestById;
    QHash<QString, int> m_manifestByPath;
    QList<SpineItem> m_spine;
    QHash<QString, int> m_spineByPath;
    QList<TocEntry> m_toc;
    mutable QList<int> m_chapterLengths;
    mutable bool m_lengthsComputed = false;
};

} // namespace yomu
