#pragma once

#include <QByteArray>
#include <QString>

namespace yomu {

struct PreparedDocument {
    QByteArray data;
    QByteArray mimeType;
};

/// Removes <script> elements and inline on*="" handlers: books must not run
/// code inside the reader (the page has access to the reader bridge).
QByteArray stripScripts(const QByteArray &document);

/// Prepares a spine document for the reader WebView:
///  * HTML named entities are converted so XML parsing succeeds;
///  * @p headInjection (user CSS + reader scripts) is inserted into <head>;
///  * the document is served as XHTML when well-formed, otherwise as HTML
///    (browsers show an error page for malformed XHTML).
PreparedDocument prepareChapterDocument(const QByteArray &source, const QString &mediaType,
                                        const QByteArray &headInjection);

/// The <head> snippet: user stylesheet, base reader stylesheet and scripts.
QByteArray readerHeadInjection(const QString &userCss, const QString &assetBaseUrl);

} // namespace yomu
