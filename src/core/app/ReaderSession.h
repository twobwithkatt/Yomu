#pragma once

#include "AppSettings.h"
#include "LibraryService.h"
#include "SyncService.h"
#include "library/Types.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

#include <memory>

namespace yomu {

class EpubBook;

/// One open book. Bridges the QML reader page, the web page script
/// (web/reader.js, through QWebChannel as object "reader") and the database.
///
/// Navigation protocol: the session decides which spine document to show and
/// emits chapterRequested(url). When the page has loaded, reader.js calls
/// jsReady() which returns the pending target (offset/fragment/end), styles and
/// highlights. Same-chapter moves are sent as script commands (command()).
class ReaderSession : public QObject
{
    Q_OBJECT
    Q_PROPERTY(yomu::LibraryService *library READ library WRITE setLibrary NOTIFY libraryChanged)
    Q_PROPERTY(yomu::AppSettings *settings READ settings WRITE setSettings NOTIFY settingsChanged)
    Q_PROPERTY(yomu::SyncService *sync READ sync WRITE setSync NOTIFY syncChanged)
    Q_PROPERTY(QString bookKey READ bookKey WRITE setBookKey NOTIFY bookKeyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY statusChanged)
    Q_PROPERTY(QString title READ title NOTIFY metadataChanged)
    Q_PROPERTY(QString author READ author NOTIFY metadataChanged)
    Q_PROPERTY(QVariantList toc READ toc NOTIFY metadataChanged)
    Q_PROPERTY(int spineCount READ spineCount NOTIFY metadataChanged)
    Q_PROPERTY(int currentSpine READ currentSpine NOTIFY locationChanged)
    Q_PROPERTY(int currentTocIndex READ currentTocIndex NOTIFY locationChanged)
    Q_PROPERTY(QString chapterTitle READ chapterTitle NOTIFY locationChanged)
    Q_PROPERTY(double percent READ percent NOTIFY locationChanged)
    Q_PROPERTY(int page READ page NOTIFY locationChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY locationChanged)
    Q_PROPERTY(bool atStart READ atStart NOTIFY locationChanged)
    Q_PROPERTY(bool atEnd READ atEnd NOTIFY locationChanged)
    Q_PROPERTY(bool isBookmarked READ isBookmarked NOTIFY bookmarksChanged)
    Q_PROPERTY(QVariantList bookmarks READ bookmarks NOTIFY bookmarksChanged)
    Q_PROPERTY(QVariantList highlights READ highlights NOTIFY highlightsChanged)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchResultsChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery NOTIFY searchResultsChanged)
    Q_PROPERTY(QVariantMap selection READ selection NOTIFY selectionChanged)
    Q_PROPERTY(QString userCss READ userCss NOTIFY styleChanged)
    /// Page-colored space the view keeps left/right of the web page (see PageLayout).
    Q_PROPERTY(int sidePadding READ sidePadding NOTIFY sidePaddingChanged)
    /// Newer position synced from another device: {percent, device, chapter, spine, offset}; empty if none.
    Q_PROPERTY(QVariantMap remotePosition READ remotePosition NOTIFY remotePositionChanged)
    Q_PROPERTY(int viewportWidth READ viewportWidth WRITE setViewportWidth NOTIFY viewportChanged)
    Q_PROPERTY(int viewportHeight READ viewportHeight WRITE setViewportHeight NOTIFY viewportChanged)

public:
    explicit ReaderSession(QObject *parent = nullptr);
    ~ReaderSession() override;

    LibraryService *library() const { return m_library; }
    void setLibrary(LibraryService *l);
    AppSettings *settings() const { return m_settings; }
    void setSettings(AppSettings *s);
    SyncService *sync() const { return m_sync; }
    void setSync(SyncService *s);
    QString bookKey() const { return m_bookKey; }
    void setBookKey(const QString &key);

    QString status() const { return m_status; }
    QString errorString() const { return m_error; }
    QString title() const;
    QString author() const;
    QVariantList toc() const { return m_toc; }
    int spineCount() const;
    int currentSpine() const { return m_location.spine; }
    int currentTocIndex() const;
    QString chapterTitle() const;
    double percent() const { return m_percent; }
    int page() const { return m_page; }
    int pageCount() const { return m_pageCount; }
    bool atStart() const { return m_location.spine == 0 && m_page == 0; }
    bool atEnd() const;
    bool isBookmarked() const;
    QVariantList bookmarks() const;
    QVariantList highlights() const;
    QVariantList searchResults() const { return m_searchResults; }
    QString searchQuery() const { return m_searchQuery; }
    QVariantMap selection() const { return m_selection; }
    QString userCss() const { return m_userCss; }
    int sidePadding() const { return m_sidePadding; }
    QVariantMap remotePosition() const { return m_remotePosition; }
    int viewportWidth() const { return m_viewportWidth; }
    void setViewportWidth(int w);
    int viewportHeight() const { return m_viewportHeight; }
    void setViewportHeight(int h);

    /// Opens the book (called automatically once library, settings and key are set).
    Q_INVOKABLE bool open();
    Q_INVOKABLE void close();

    // ---- Navigation (from UI) -------------------------------------------------
    Q_INVOKABLE void nextPage();
    Q_INVOKABLE void prevPage();
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void prevChapter();
    Q_INVOKABLE void goToSpine(int spine, const QString &fragment = {});
    Q_INVOKABLE void goToToc(int tocIndex);
    Q_INVOKABLE void goToPercent(double fraction);
    Q_INVOKABLE void goToLocation(int spine, int charOffset);
    Q_INVOKABLE void goToBookmark(const QString &id);
    Q_INVOKABLE void goToHighlight(const QString &id);
    /// Handles a link clicked in the page; returns true if handled internally.
    Q_INVOKABLE bool openLink(const QUrl &url);

    // ---- Annotations ----------------------------------------------------------
    Q_INVOKABLE void toggleBookmark();
    Q_INVOKABLE QString addBookmark();
    Q_INVOKABLE void removeBookmark(const QString &id);
    Q_INVOKABLE QString highlightSelection(const QString &color, const QString &note = {});
    Q_INVOKABLE void updateHighlight(const QString &id, const QString &color, const QString &note);
    Q_INVOKABLE void removeHighlight(const QString &id);
    Q_INVOKABLE QVariantMap highlight(const QString &id) const;
    Q_INVOKABLE void clearSelection();

    // ---- Cross-device position ----------------------------------------------------
    /// Looks for a newer position from another device in the database (after a sync).
    Q_INVOKABLE void checkRemoteProgress();
    Q_INVOKABLE void acceptRemotePosition();
    Q_INVOKABLE void dismissRemotePosition();

    // ---- Search -----------------------------------------------------------------
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void clearSearch();

    /// Book-wide fraction for a TOC entry / spine (for slider ticks).
    Q_INVOKABLE double fractionOfSpine(int spine) const;
    Q_INVOKABLE QString chapterTitleAt(double fraction) const;
    Q_INVOKABLE QUrl chapterUrl(int spine) const;

    // ---- JavaScript bridge (called by web/reader.js) ---------------------------
    Q_INVOKABLE QString jsReady(const QString &href);
    Q_INVOKABLE void jsRelocated(int spine, int startOffset, int endOffset, int page, int pageCount);
    Q_INVOKABLE void jsBoundary(int direction);
    Q_INVOKABLE void jsSelection(int spine, int start, int end, const QString &text, double x, double y, double w,
                                 double h);
    Q_INVOKABLE void jsHighlightTapped(const QString &id, double x, double y, double w, double h);
    Q_INVOKABLE void jsTap(const QString &zone);
    Q_INVOKABLE void jsKey(const QString &key);

    /// Visible text of a spine document (cached).
    QString chapterText(int spine) const;
    const EpubBook *book() const { return m_book.get(); }
    Locator location() const { return m_location; }

Q_SIGNALS:
    void libraryChanged();
    void settingsChanged();
    void syncChanged();
    void bookKeyChanged();
    void statusChanged();
    void metadataChanged();
    void locationChanged();
    void bookmarksChanged();
    void highlightsChanged();
    void searchResultsChanged();
    void selectionChanged();
    void styleChanged();
    void viewportChanged();
    void sidePaddingChanged();
    void remotePositionChanged();

    /// The view must load this URL (a new spine document).
    void chapterRequested(const QUrl &url);
    /// The view must run this JavaScript in the page.
    void command(const QString &script);
    void highlightTapped(const QString &id, double x, double y, double w, double h);
    void tapped(const QString &zone);
    void keyPressed(const QString &key);
    void externalLinkRequested(const QUrl &url);

private:
    enum class TargetKind { Offset, Fragment, End, Start };
    struct Target {
        TargetKind kind = TargetKind::Start;
        int offset = 0;
        QString fragment;
    };
    void navigate(int spine, const Target &target);
    void maybeOpen();
    void setStatus(const QString &status, const QString &error = {});
    void updateStyle();
    void saveProgress();
    void pushHighlights();
    QJsonObject targetJson(const Target &t) const;
    QJsonArray chapterHighlightsJson(int spine) const;
    QVariantMap bookmarkToVariant(const Bookmark &b) const;
    QString snippetAt(int spine, int offset, int length = 80) const;

    QPointer<LibraryService> m_library;
    QPointer<AppSettings> m_settings;
    QPointer<SyncService> m_sync;
    QString m_bookKey;
    std::shared_ptr<EpubBook> m_book;
    QString m_status = QStringLiteral("idle");
    QString m_error;
    QVariantList m_toc;

    Locator m_location;
    int m_pageEndOffset = 0;
    double m_percent = 0.0;
    int m_page = 0;
    int m_pageCount = 1;
    int m_loadedSpine = -1;
    bool m_pageReady = false;
    Target m_pendingTarget;
    bool m_hasLocation = false;
    // The position restored at open is not "reading": it must not be saved with a
    // fresh timestamp, or a stale device would overwrite newer progress from another one.
    Locator m_restored;
    bool m_moved = false;
    qint64 m_lastSaveAt = 0;
    qint64 m_handledRemoteAt = 0;
    QVariantMap m_remotePosition;

    QList<Bookmark> m_bookmarks;
    QList<Highlight> m_highlights;
    QVariantList m_searchResults;
    QString m_searchQuery;
    QVariantMap m_selection;
    QString m_userCss;
    int m_sidePadding = 0;
    int m_viewportWidth = 1000;
    int m_viewportHeight = 800;
    QTimer m_saveTimer;
    mutable QHash<int, QString> m_textCache;
};

} // namespace yomu
