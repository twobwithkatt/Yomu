#include "BookSearch.h"

#include "EpubBook.h"
#include "TextExtractor.h"

namespace yomu {

namespace {

QString tidy(QString s)
{
    s.replace(QLatin1Char('\n'), QLatin1Char(' '));
    s.replace(QLatin1Char('\t'), QLatin1Char(' '));
    s.replace(QLatin1Char('\r'), QLatin1Char(' '));
    return s.simplified();
}

} // namespace

QList<SearchHit> BookSearch::searchText(const QString &text, const QString &query, int spineIndex, int maxHits,
                                        int contextChars)
{
    QList<SearchHit> hits;
    const QString needle = text::fold(query.simplified());
    if (needle.isEmpty() || text.isEmpty() || maxHits <= 0)
        return hits;

    QList<int> map;
    const QString hay = text::fold(text, &map);
    qsizetype from = 0;
    while (hits.size() < maxHits) {
        const qsizetype pos = hay.indexOf(needle, from);
        if (pos < 0)
            break;
        const int start = map.at(pos);
        const qsizetype lastFolded = pos + needle.size() - 1;
        int end = map.at(lastFolded) + 1;
        // Extend over combining marks that belonged to the last character.
        while (end < text.size() && text.at(end).category() == QChar::Mark_NonSpacing)
            ++end;
        SearchHit hit;
        hit.spineIndex = spineIndex;
        hit.start = start;
        hit.end = end;
        hit.match = text.mid(start, end - start);
        const int b = qMax(0, start - contextChars);
        const QString rawBefore = text.mid(b, start - b);
        const QString rawAfter = text.mid(end, contextChars);
        hit.before = tidy(rawBefore);
        // Keep the word boundary next to the match ("sáng mùa", not "sángmùa").
        if (!hit.before.isEmpty() && !rawBefore.isEmpty() && rawBefore.back().isSpace())
            hit.before.append(QLatin1Char(' '));
        if (b > 0)
            hit.before.prepend(QChar(0x2026));
        hit.after = tidy(rawAfter);
        if (!hit.after.isEmpty() && !rawAfter.isEmpty() && rawAfter.front().isSpace())
            hit.after.prepend(QLatin1Char(' '));
        if (end + contextChars < text.size())
            hit.after.append(QChar(0x2026));
        hits.append(hit);
        from = pos + qMax<qsizetype>(1, needle.size());
    }
    return hits;
}

QList<SearchHit> BookSearch::searchBook(const EpubBook &book, const QString &query, int maxHits)
{
    QList<SearchHit> all;
    const auto &spine = book.spine();
    for (int i = 0; i < spine.size() && all.size() < maxHits; ++i) {
        const auto data = book.readFile(spine.at(i).path);
        if (!data)
            continue;
        auto hits = searchText(text::visibleText(*data), query, i, maxHits - int(all.size()));
        const QString title = book.chapterTitle(i);
        for (auto &h : hits)
            h.chapterTitle = title;
        all.append(hits);
    }
    return all;
}

} // namespace yomu
