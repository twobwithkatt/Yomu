#include "ReaderSession.h"

#include "AppSettings.h"
#include "LibraryService.h"
#include "SyncService.h"
#include "epub/BookSearch.h"
#include "epub/EpubBook.h"
#include "epub/EpubPaths.h"
#include "epub/TextExtractor.h"
#include "library/Database.h"
#include "reader/ContentRegistry.h"
#include "reader/ReaderStyle.h"

#include <QJsonDocument>

#include <algorithm>

namespace yomu {

namespace {

QString jsCall(const QString &fn, const QJsonValue &arg)
{
    QJsonArray wrapper{arg};
    QString json = QString::fromUtf8(QJsonDocument(wrapper).toJson(QJsonDocument::Compact));
    // strip the [ ] wrapper: valid JSON is valid JS (U+2028/9 are fine since ES2019)
    json = json.mid(1, json.size() - 2);
    return QStringLiteral("window.yomu && yomu.%1(%2);").arg(fn, json);
}

const QStringList HighlightColors = {QStringLiteral("yellow"), QStringLiteral("green"), QStringLiteral("blue"),
                                     QStringLiteral("pink"), QStringLiteral("purple")};

} // namespace

ReaderSession::ReaderSession(QObject *parent)
    : QObject(parent)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(400);
    connect(&m_saveTimer, &QTimer::timeout, this, &ReaderSession::saveProgress);
}

ReaderSession::~ReaderSession() { close(); }

void ReaderSession::setLibrary(LibraryService *l)
{
    if (m_library == l)
        return;
    m_library = l;
    Q_EMIT libraryChanged();
    maybeOpen();
}

void ReaderSession::setSettings(AppSettings *s)
{
    if (m_settings == s)
        return;
    if (m_settings)
        disconnect(m_settings, nullptr, this, nullptr);
    m_settings = s;
    if (m_settings) {
        connect(m_settings, &AppSettings::readerStyleChanged, this, &ReaderSession::updateStyle);
        connect(m_settings, &AppSettings::pageAnimationChanged, this, [this] {
            Q_EMIT command(jsCall(QStringLiteral("setAnimation"), m_settings->pageAnimation()));
        });
    }
    Q_EMIT settingsChanged();
    updateStyle();
    maybeOpen();
}

void ReaderSession::setSync(SyncService *s)
{
    if (m_sync == s)
        return;
    if (m_sync)
        disconnect(m_sync, nullptr, this, nullptr);
    m_sync = s;
    if (m_sync)
        connect(m_sync, &SyncService::synced, this, [this](int changes, bool) {
            if (changes > 0)
                checkRemoteProgress();
        });
    Q_EMIT syncChanged();
}

void ReaderSession::setBookKey(const QString &key)
{
    if (m_bookKey == key)
        return;
    close();
    m_bookKey = key;
    Q_EMIT bookKeyChanged();
    maybeOpen();
}

void ReaderSession::maybeOpen()
{
    if (m_library && m_settings && !m_bookKey.isEmpty() && !m_book)
        open();
}

void ReaderSession::setStatus(const QString &status, const QString &error)
{
    m_status = status;
    m_error = error;
    Q_EMIT statusChanged();
}

void ReaderSession::setViewportWidth(int w)
{
    if (w == m_viewportWidth || w <= 0)
        return;
    m_viewportWidth = w;
    Q_EMIT viewportChanged();
    updateStyle();
}

void ReaderSession::setViewportHeight(int h)
{
    if (h == m_viewportHeight || h <= 0)
        return;
    m_viewportHeight = h;
    Q_EMIT viewportChanged();
    updateStyle();
}

void ReaderSession::updateStyle()
{
    if (!m_settings)
        return;
    const ReaderStyle style = m_settings->readerStyle();
    const int padding = pageLayout(style, m_viewportWidth, m_viewportHeight).sidePadding;
    if (padding != m_sidePadding) {
        m_sidePadding = padding;
        Q_EMIT sidePaddingChanged();
    }
    const QString css = buildReaderCss(style, m_viewportWidth, m_viewportHeight);
    if (css == m_userCss)
        return;
    m_userCss = css;
    ContentRegistry::instance().setUserCss(css);
    Q_EMIT styleChanged();
    if (m_pageReady)
        Q_EMIT command(jsCall(QStringLiteral("setStyle"), css));
}

bool ReaderSession::open()
{
    if (!m_library || m_bookKey.isEmpty())
        return false;
    const QString path = m_library->localPath(m_bookKey);
    if (path.isEmpty()) {
        setStatus(QStringLiteral("error"), tr("This book has not been downloaded yet."));
        return false;
    }
    setStatus(QStringLiteral("loading"));
    auto book = std::make_shared<EpubBook>();
    if (!book->open(path)) {
        setStatus(QStringLiteral("error"), tr("Could not open the book: %1").arg(book->errorString()));
        return false;
    }
    m_book = book;
    m_textCache.clear();
    ContentRegistry::instance().registerBook(m_bookKey, m_book);
    updateStyle();

    m_toc.clear();
    const auto &toc = m_book->toc();
    for (int i = 0; i < toc.size(); ++i) {
        const auto &e = toc.at(i);
        m_toc.append(QVariantMap{{QStringLiteral("index"), i},
                                 {QStringLiteral("title"), e.title},
                                 {QStringLiteral("depth"), e.depth},
                                 {QStringLiteral("spine"), e.spineIndex},
                                 {QStringLiteral("fragment"), e.fragment}});
    }

    Database *db = m_library->database();
    m_bookmarks = db->bookmarks(m_bookKey);
    m_highlights = db->highlights(m_bookKey);
    m_library->markOpened(m_bookKey);

    Target start;
    int spine = 0;
    if (const auto p = db->progress(m_bookKey)) {
        spine = qBound(0, p->locator.spine, spineCount() - 1);
        start.kind = TargetKind::Offset;
        start.offset = p->locator.charOffset;
        m_location = p->locator;
        m_percent = p->percent;
        m_hasLocation = true;
        m_handledRemoteAt = p->updatedAt;
    } else {
        // Skip a leading non-linear item (e.g. cover) only if it is marked so.
        const auto &sp = m_book->spine();
        while (spine < sp.size() - 1 && !sp.at(spine).linear)
            ++spine;
        m_location = Locator{spine, 0, 0.0};
    }
    m_restored = m_location;
    m_restored.spine = spine;
    m_moved = false;
    m_lastSaveAt = 0;
    if (!m_remotePosition.isEmpty()) {
        m_remotePosition.clear();
        Q_EMIT remotePositionChanged();
    }
    Q_EMIT metadataChanged();
    Q_EMIT bookmarksChanged();
    Q_EMIT highlightsChanged();
    setStatus(QStringLiteral("ready"));
    navigate(spine, start);
    // Pull what other devices did since our last sync; a newer position is offered.
    if (m_sync)
        m_sync->syncNow();
    return true;
}

void ReaderSession::close()
{
    if (!m_book)
        return;
    if (m_saveTimer.isActive()) {
        m_saveTimer.stop();
        saveProgress();
    }
    ContentRegistry::instance().unregisterBook(m_bookKey);
    m_book.reset();
    m_textCache.clear();
    m_loadedSpine = -1;
    m_pageReady = false;
    if (m_sync)
        m_sync->scheduleSync();
}

QString ReaderSession::title() const { return m_book ? m_book->metadata().title : QString(); }
QString ReaderSession::author() const { return m_book ? m_book->metadata().authors.join(QStringLiteral(", ")) : QString(); }
int ReaderSession::spineCount() const { return m_book ? int(m_book->spine().size()) : 0; }

QString ReaderSession::chapterTitle() const { return m_book ? m_book->chapterTitle(m_location.spine) : QString(); }

int ReaderSession::currentTocIndex() const
{
    if (!m_book)
        return -1;
    // Last TOC entry at or before the current position.
    int best = -1;
    const auto &toc = m_book->toc();
    for (int i = 0; i < toc.size(); ++i) {
        if (toc.at(i).spineIndex >= 0 && toc.at(i).spineIndex <= m_location.spine)
            best = i;
    }
    return best;
}

bool ReaderSession::atEnd() const { return m_location.spine >= spineCount() - 1 && m_page >= m_pageCount - 1; }

QUrl ReaderSession::chapterUrl(int spine) const
{
    if (!m_book || spine < 0 || spine >= spineCount())
        return {};
    return ContentRegistry::urlFor(m_bookKey, m_book->spine().at(spine).path);
}

QString ReaderSession::chapterText(int spine) const
{
    if (!m_book || spine < 0 || spine >= spineCount())
        return {};
    auto it = m_textCache.constFind(spine);
    if (it != m_textCache.constEnd())
        return it.value();
    const auto data = m_book->readFile(m_book->spine().at(spine).path);
    const QString text = data ? text::visibleText(*data) : QString();
    m_textCache.insert(spine, text);
    return text;
}

QString ReaderSession::snippetAt(int spine, int offset, int length) const
{
    const QString text = chapterText(spine);
    QString s = text.mid(qBound(0, offset, int(text.size())), length).simplified();
    if (s.size() >= length - 5)
        s.append(QChar(0x2026));
    return s;
}

double ReaderSession::fractionOfSpine(int spine) const { return m_book ? m_book->fractionFor(spine, 0) : 0.0; }

QString ReaderSession::chapterTitleAt(double fraction) const
{
    if (!m_book)
        return {};
    return m_book->chapterTitle(m_book->positionFor(fraction).first);
}

// ---- Navigation ----------------------------------------------------------------

QJsonObject ReaderSession::targetJson(const Target &t) const
{
    switch (t.kind) {
    case TargetKind::Offset:
        return {{QStringLiteral("type"), QStringLiteral("offset")}, {QStringLiteral("offset"), t.offset}};
    case TargetKind::Fragment:
        return {{QStringLiteral("type"), QStringLiteral("fragment")}, {QStringLiteral("id"), t.fragment}};
    case TargetKind::End:
        return {{QStringLiteral("type"), QStringLiteral("end")}};
    case TargetKind::Start:
        break;
    }
    return {{QStringLiteral("type"), QStringLiteral("start")}};
}

void ReaderSession::navigate(int spine, const Target &target)
{
    if (!m_book || spineCount() == 0)
        return;
    spine = qBound(0, spine, spineCount() - 1);
    clearSelection();
    if (spine == m_loadedSpine && m_pageReady) {
        Q_EMIT command(jsCall(QStringLiteral("goTo"), targetJson(target)));
        return;
    }
    m_pendingTarget = target;
    m_loadedSpine = spine;
    m_pageReady = false;
    Q_EMIT chapterRequested(chapterUrl(spine));
}

void ReaderSession::nextPage()
{
    if (m_pageReady)
        Q_EMIT command(QStringLiteral("window.yomu && yomu.next();"));
}

void ReaderSession::prevPage()
{
    if (m_pageReady)
        Q_EMIT command(QStringLiteral("window.yomu && yomu.prev();"));
}

void ReaderSession::nextChapter()
{
    if (m_location.spine + 1 < spineCount())
        navigate(m_location.spine + 1, Target{TargetKind::Start, 0, {}});
}

void ReaderSession::prevChapter()
{
    if (m_location.spine > 0)
        navigate(m_location.spine - 1, Target{TargetKind::Start, 0, {}});
}

void ReaderSession::goToSpine(int spine, const QString &fragment)
{
    Target t;
    if (!fragment.isEmpty()) {
        t.kind = TargetKind::Fragment;
        t.fragment = fragment;
    }
    navigate(spine, t);
}

void ReaderSession::goToToc(int tocIndex)
{
    if (!m_book || tocIndex < 0 || tocIndex >= m_book->toc().size())
        return;
    const auto &e = m_book->toc().at(tocIndex);
    if (e.spineIndex < 0)
        return;
    goToSpine(e.spineIndex, e.fragment);
}

void ReaderSession::goToPercent(double fraction)
{
    if (!m_book)
        return;
    const auto [spine, offset] = m_book->positionFor(fraction);
    goToLocation(spine, offset);
}

void ReaderSession::goToLocation(int spine, int charOffset)
{
    navigate(spine, Target{TargetKind::Offset, qMax(0, charOffset), {}});
}

void ReaderSession::goToBookmark(const QString &id)
{
    for (const auto &b : std::as_const(m_bookmarks)) {
        if (b.id == id) {
            goToLocation(b.locator.spine, b.locator.charOffset);
            return;
        }
    }
}

void ReaderSession::goToHighlight(const QString &id)
{
    for (const auto &h : std::as_const(m_highlights)) {
        if (h.id == id) {
            goToLocation(h.spine, h.start);
            return;
        }
    }
}

bool ReaderSession::openLink(const QUrl &url)
{
    if (!m_book)
        return false;
    if (url.scheme() != ContentRegistry::scheme()) {
        if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")
            || url.scheme() == QLatin1String("mailto"))
            Q_EMIT externalLinkRequested(url);
        return true;
    }
    const auto parsed = ContentRegistry::parse(url);
    if (parsed.bookKey != m_bookKey)
        return true;
    const int spine = m_book->spineIndexOf(parsed.path);
    if (spine < 0)
        return true; // not a readable document; ignore
    goToSpine(spine, parsed.fragment);
    return true;
}

// ---- JS bridge -------------------------------------------------------------------

QString ReaderSession::jsReady(const QString &href)
{
    if (!m_book)
        return QStringLiteral("{}");
    const auto parsed = ContentRegistry::parse(QUrl(href));
    int spine = m_book->spineIndexOf(parsed.path);
    if (spine < 0)
        spine = m_loadedSpine;
    if (spine != m_loadedSpine) {
        // Page navigated on its own (shouldn't happen, links are intercepted).
        m_loadedSpine = spine;
        m_pendingTarget = Target{};
    }
    m_pageReady = true;
    QJsonObject init{{QStringLiteral("spine"), spine},
                     {QStringLiteral("target"), targetJson(m_pendingTarget)},
                     {QStringLiteral("css"), m_userCss},
                     {QStringLiteral("animate"), m_settings ? m_settings->pageAnimation() : true},
                     {QStringLiteral("highlights"), chapterHighlightsJson(spine)}};
    m_pendingTarget = Target{};
    return QString::fromUtf8(QJsonDocument(init).toJson(QJsonDocument::Compact));
}

void ReaderSession::jsRelocated(int spine, int startOffset, int endOffset, int page, int pageCount)
{
    if (!m_book || spine < 0 || spine >= spineCount())
        return;
    m_location.spine = spine;
    m_location.charOffset = qMax(0, startOffset);
    m_location.progression = pageCount > 1 ? double(page) / double(pageCount - 1) : 0.0;
    m_pageEndOffset = qMax(startOffset, endOffset);
    m_page = qMax(0, page);
    m_pageCount = qMax(1, pageCount);
    m_percent = m_book->fractionFor(spine, startOffset);
    if (atEnd())
        m_percent = 1.0;
    m_hasLocation = true;
    Q_EMIT locationChanged();
    Q_EMIT bookmarksChanged(); // isBookmarked depends on the page
    if (!m_moved) {
        // Still showing the restored page (also after re-layouts): nothing was read yet.
        const bool onRestoredPage = spine == m_restored.spine && m_restored.charOffset >= startOffset
                                 && m_restored.charOffset < qMax(endOffset, startOffset + 1);
        if (onRestoredPage)
            return;
        m_moved = true;
    }
    m_saveTimer.start();
}

void ReaderSession::jsBoundary(int direction)
{
    if (direction > 0 && m_location.spine + 1 < spineCount())
        navigate(m_location.spine + 1, Target{TargetKind::Start, 0, {}});
    else if (direction < 0 && m_location.spine > 0)
        navigate(m_location.spine - 1, Target{TargetKind::End, 0, {}});
}

void ReaderSession::jsSelection(int spine, int start, int end, const QString &text, double x, double y, double w, double h)
{
    if (start < 0 || end <= start || text.trimmed().isEmpty()) {
        if (!m_selection.isEmpty()) {
            m_selection.clear();
            Q_EMIT selectionChanged();
        }
        return;
    }
    m_selection = QVariantMap{{QStringLiteral("spine"), spine}, {QStringLiteral("start"), start},
                              {QStringLiteral("end"), end},     {QStringLiteral("text"), text},
                              {QStringLiteral("x"), x},         {QStringLiteral("y"), y},
                              {QStringLiteral("width"), w},     {QStringLiteral("height"), h}};
    Q_EMIT selectionChanged();
}

void ReaderSession::jsHighlightTapped(const QString &id, double x, double y, double w, double h)
{
    Q_EMIT highlightTapped(id, x, y, w, h);
}

void ReaderSession::jsTap(const QString &zone) { Q_EMIT tapped(zone); }

void ReaderSession::jsKey(const QString &key) { Q_EMIT keyPressed(key); }

void ReaderSession::clearSelection()
{
    if (m_selection.isEmpty())
        return;
    m_selection.clear();
    Q_EMIT selectionChanged();
    if (m_pageReady)
        Q_EMIT command(QStringLiteral("window.yomu && yomu.clearSelection();"));
}

// ---- Progress ----------------------------------------------------------------------

void ReaderSession::saveProgress()
{
    if (!m_library || !m_book || !m_hasLocation)
        return;
    ReadingProgress p;
    p.bookKey = m_bookKey;
    p.locator = m_location;
    p.percent = m_percent;
    p.updatedAt = nowMs();
    p.device = m_settings ? m_settings->deviceName() : QString();
    m_library->database()->saveProgress(p);
    m_lastSaveAt = p.updatedAt;
    m_library->refreshBook(m_bookKey);
    if (m_sync)
        m_sync->scheduleSync();
}

// ---- Cross-device position -----------------------------------------------------------

void ReaderSession::checkRemoteProgress()
{
    if (!m_library || !m_book)
        return;
    const auto p = m_library->database()->progress(m_bookKey);
    if (!p || p->updatedAt <= m_lastSaveAt || p->updatedAt <= m_handledRemoteAt)
        return;
    const QString myDevice = m_settings ? m_settings->deviceName() : QString();
    m_handledRemoteAt = p->updatedAt;
    if (p->device == myDevice)
        return;
    // Same place (within a few lines)? Nothing to offer.
    const bool samePlace = p->locator.spine == m_location.spine
                        && qAbs(p->locator.charOffset - m_location.charOffset) < 200;
    if (samePlace)
        return;
    m_remotePosition = QVariantMap{{QStringLiteral("percent"), p->percent},
                                   {QStringLiteral("device"), p->device},
                                   {QStringLiteral("chapter"), m_book->chapterTitle(p->locator.spine)},
                                   {QStringLiteral("spine"), p->locator.spine},
                                   {QStringLiteral("offset"), p->locator.charOffset},
                                   {QStringLiteral("updatedAt"), p->updatedAt}};
    Q_EMIT remotePositionChanged();
}

void ReaderSession::acceptRemotePosition()
{
    if (m_remotePosition.isEmpty())
        return;
    const int spine = m_remotePosition.value(QStringLiteral("spine")).toInt();
    const int offset = m_remotePosition.value(QStringLiteral("offset")).toInt();
    m_remotePosition.clear();
    Q_EMIT remotePositionChanged();
    goToLocation(spine, offset);
}

void ReaderSession::dismissRemotePosition()
{
    if (m_remotePosition.isEmpty())
        return;
    m_remotePosition.clear();
    Q_EMIT remotePositionChanged();
}

// ---- Bookmarks -----------------------------------------------------------------------

bool ReaderSession::isBookmarked() const
{
    const int start = m_location.charOffset;
    const int end = qMax(m_pageEndOffset, start + 1);
    return std::any_of(m_bookmarks.cbegin(), m_bookmarks.cend(), [&](const Bookmark &b) {
        return b.locator.spine == m_location.spine && b.locator.charOffset >= start && b.locator.charOffset < end;
    });
}

QVariantMap ReaderSession::bookmarkToVariant(const Bookmark &b) const
{
    return {{QStringLiteral("id"), b.id},
            {QStringLiteral("label"), b.label},
            {QStringLiteral("chapter"), m_book ? m_book->chapterTitle(b.locator.spine) : QString()},
            {QStringLiteral("spine"), b.locator.spine},
            {QStringLiteral("offset"), b.locator.charOffset},
            {QStringLiteral("percent"), b.percent},
            {QStringLiteral("createdAt"), b.createdAt}};
}

QVariantList ReaderSession::bookmarks() const
{
    QVariantList out;
    for (const auto &b : m_bookmarks)
        out.append(bookmarkToVariant(b));
    return out;
}

QString ReaderSession::addBookmark()
{
    if (!m_library || !m_book)
        return {};
    Bookmark b;
    b.id = newId();
    b.bookKey = m_bookKey;
    b.locator = m_location;
    b.percent = m_percent;
    b.label = snippetAt(m_location.spine, m_location.charOffset);
    if (b.label.isEmpty())
        b.label = chapterTitle();
    b.createdAt = b.updatedAt = nowMs();
    m_library->database()->saveBookmark(b);
    m_bookmarks.append(b);
    std::sort(m_bookmarks.begin(), m_bookmarks.end(), [](const Bookmark &a, const Bookmark &c) {
        return a.locator.spine != c.locator.spine ? a.locator.spine < c.locator.spine
                                                  : a.locator.charOffset < c.locator.charOffset;
    });
    Q_EMIT bookmarksChanged();
    if (m_sync)
        m_sync->scheduleSync();
    return b.id;
}

void ReaderSession::removeBookmark(const QString &id)
{
    if (!m_library)
        return;
    const auto it = std::find_if(m_bookmarks.begin(), m_bookmarks.end(), [&](const Bookmark &b) { return b.id == id; });
    if (it == m_bookmarks.end())
        return;
    m_library->database()->deleteBookmark(id, nowMs());
    m_bookmarks.erase(it);
    Q_EMIT bookmarksChanged();
    if (m_sync)
        m_sync->scheduleSync();
}

void ReaderSession::toggleBookmark()
{
    if (!isBookmarked()) {
        addBookmark();
        return;
    }
    const int start = m_location.charOffset;
    const int end = qMax(m_pageEndOffset, start + 1);
    QStringList ids;
    for (const auto &b : std::as_const(m_bookmarks)) {
        if (b.locator.spine == m_location.spine && b.locator.charOffset >= start && b.locator.charOffset < end)
            ids << b.id;
    }
    for (const auto &id : ids)
        removeBookmark(id);
}

// ---- Highlights ----------------------------------------------------------------------

QVariantList ReaderSession::highlights() const
{
    QVariantList out;
    for (const auto &h : m_highlights) {
        out.append(QVariantMap{{QStringLiteral("id"), h.id},
                               {QStringLiteral("text"), h.text},
                               {QStringLiteral("note"), h.note},
                               {QStringLiteral("color"), h.color},
                               {QStringLiteral("spine"), h.spine},
                               {QStringLiteral("start"), h.start},
                               {QStringLiteral("chapter"), m_book ? m_book->chapterTitle(h.spine) : QString()},
                               {QStringLiteral("percent"), m_book ? m_book->fractionFor(h.spine, h.start) : 0.0},
                               {QStringLiteral("createdAt"), h.createdAt}});
    }
    return out;
}

QVariantMap ReaderSession::highlight(const QString &id) const
{
    for (const auto &h : m_highlights) {
        if (h.id == id)
            return {{QStringLiteral("id"), h.id}, {QStringLiteral("text"), h.text}, {QStringLiteral("note"), h.note},
                    {QStringLiteral("color"), h.color}};
    }
    return {};
}

QJsonArray ReaderSession::chapterHighlightsJson(int spine) const
{
    QJsonArray arr;
    for (const auto &h : m_highlights) {
        if (h.spine == spine) {
            arr.append(QJsonObject{{QStringLiteral("id"), h.id},
                                   {QStringLiteral("start"), h.start},
                                   {QStringLiteral("end"), h.end},
                                   {QStringLiteral("color"), h.color},
                                   {QStringLiteral("note"), !h.note.isEmpty()}});
        }
    }
    return arr;
}

void ReaderSession::pushHighlights()
{
    Q_EMIT highlightsChanged();
    if (m_pageReady)
        Q_EMIT command(jsCall(QStringLiteral("setHighlights"), chapterHighlightsJson(m_loadedSpine)));
    if (m_sync)
        m_sync->scheduleSync();
}

QString ReaderSession::highlightSelection(const QString &color, const QString &note)
{
    if (!m_library || m_selection.isEmpty())
        return {};
    Highlight h;
    h.id = newId();
    h.bookKey = m_bookKey;
    h.spine = m_selection.value(QStringLiteral("spine")).toInt();
    h.start = m_selection.value(QStringLiteral("start")).toInt();
    h.end = m_selection.value(QStringLiteral("end")).toInt();
    h.text = m_selection.value(QStringLiteral("text")).toString().simplified();
    h.color = HighlightColors.contains(color) ? color : HighlightColors.first();
    h.note = note;
    h.createdAt = h.updatedAt = nowMs();
    // Merge with overlapping highlights of the same chapter.
    for (auto it = m_highlights.begin(); it != m_highlights.end();) {
        if (it->spine == h.spine && it->start < h.end && h.start < it->end) {
            const QString chapter = chapterText(h.spine);
            h.start = qMin(h.start, it->start);
            h.end = qMax(h.end, it->end);
            if (!chapter.isEmpty())
                h.text = chapter.mid(h.start, h.end - h.start).simplified();
            if (h.note.isEmpty())
                h.note = it->note;
            m_library->database()->deleteHighlight(it->id, nowMs());
            it = m_highlights.erase(it);
        } else {
            ++it;
        }
    }
    m_library->database()->saveHighlight(h);
    m_highlights.append(h);
    std::sort(m_highlights.begin(), m_highlights.end(), [](const Highlight &a, const Highlight &b) {
        return a.spine != b.spine ? a.spine < b.spine : a.start < b.start;
    });
    clearSelection();
    pushHighlights();
    return h.id;
}

void ReaderSession::updateHighlight(const QString &id, const QString &color, const QString &note)
{
    if (!m_library)
        return;
    for (auto &h : m_highlights) {
        if (h.id != id)
            continue;
        if (HighlightColors.contains(color))
            h.color = color;
        h.note = note;
        h.updatedAt = nowMs();
        m_library->database()->saveHighlight(h);
        pushHighlights();
        return;
    }
}

void ReaderSession::removeHighlight(const QString &id)
{
    if (!m_library)
        return;
    const auto it = std::find_if(m_highlights.begin(), m_highlights.end(), [&](const Highlight &h) { return h.id == id; });
    if (it == m_highlights.end())
        return;
    m_library->database()->deleteHighlight(id, nowMs());
    m_highlights.erase(it);
    pushHighlights();
}

// ---- Search ------------------------------------------------------------------------------

void ReaderSession::search(const QString &query)
{
    m_searchQuery = query;
    m_searchResults.clear();
    if (m_book && !query.trimmed().isEmpty()) {
        const auto &spine = m_book->spine();
        for (int i = 0; i < spine.size() && m_searchResults.size() < 500; ++i) {
            const auto hits = BookSearch::searchText(chapterText(i), query, i, 500 - int(m_searchResults.size()));
            const QString title = m_book->chapterTitle(i);
            for (const auto &hit : hits) {
                m_searchResults.append(QVariantMap{{QStringLiteral("spine"), hit.spineIndex},
                                                   {QStringLiteral("start"), hit.start},
                                                   {QStringLiteral("end"), hit.end},
                                                   {QStringLiteral("before"), hit.before},
                                                   {QStringLiteral("match"), hit.match},
                                                   {QStringLiteral("after"), hit.after},
                                                   {QStringLiteral("chapter"), title},
                                                   {QStringLiteral("percent"), m_book->fractionFor(i, hit.start)}});
            }
        }
    }
    Q_EMIT searchResultsChanged();
}

void ReaderSession::clearSearch()
{
    m_searchQuery.clear();
    m_searchResults.clear();
    Q_EMIT searchResultsChanged();
}

} // namespace yomu
