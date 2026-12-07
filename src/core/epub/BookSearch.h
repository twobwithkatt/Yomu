#pragma once

#include <QList>
#include <QString>

namespace yomu {

class EpubBook;

struct SearchHit {
    int spineIndex = 0;
    int start = 0;     ///< UTF-16 offset in chapter visible text
    int end = 0;
    QString before;    ///< context preceding the match
    QString match;
    QString after;
    QString chapterTitle;
};

/// Diacritic- and case-insensitive full text search.
class BookSearch
{
public:
    /// Search one chapter's visible text. @p contextChars per side.
    static QList<SearchHit> searchText(const QString &text, const QString &query, int spineIndex,
                                       int maxHits = 200, int contextChars = 40);

    /// Search the whole book (stops after @p maxHits).
    static QList<SearchHit> searchBook(const EpubBook &book, const QString &query, int maxHits = 500);
};

} // namespace yomu
