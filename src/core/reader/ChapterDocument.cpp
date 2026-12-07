#include "ChapterDocument.h"

#include "util/XmlUtil.h"

#include <QRegularExpression>

namespace yomu {

QByteArray stripScripts(const QByteArray &document)
{
    static const QRegularExpression paired(QStringLiteral("<(?:[a-zA-Z0-9]+:)?script\\b[^>]*>.*?</(?:[a-zA-Z0-9]+:)?script\\s*>"),
                                           QRegularExpression::CaseInsensitiveOption
                                               | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression selfClosing(QStringLiteral("<(?:[a-zA-Z0-9]+:)?script\\b[^>]*/>"),
                                                QRegularExpression::CaseInsensitiveOption);
    // Only inside a start tag: "<tag ... onxxx='...'".
    static const QRegularExpression handlers(QStringLiteral("(<[a-zA-Z][^<>]*?)\\s+on[a-zA-Z]+\\s*=\\s*(?:\"[^\"]*\"|'[^']*')"),
                                             QRegularExpression::CaseInsensitiveOption);
    if (!document.contains("script") && !document.contains("SCRIPT") && !document.contains(" on")
        && !document.contains(" ON"))
        return document;
    // Latin-1 keeps a 1:1 byte mapping so UTF-8 content survives untouched.
    QString view = QString::fromLatin1(document);
    view.remove(selfClosing); // first, so a later </script> can't pair with it
    view.remove(paired);
    for (int guard = 0; guard < 64; ++guard) { // a tag may carry several handlers
        const QString before = view;
        view.replace(handlers, QStringLiteral("\\1"));
        if (view == before)
            break;
    }
    return view.toLatin1();
}

PreparedDocument prepareChapterDocument(const QByteArray &source, const QString &mediaType,
                                        const QByteArray &headInjection)
{
    const bool declaredHtml = mediaType == QLatin1String("text/html");
    QByteArray doc = xml::sanitizeEntities(stripScripts(source));
    const bool wellFormed = !declaredHtml && xml::isWellFormed(doc);
    if (!wellFormed)
        doc = stripScripts(source); // let the lenient HTML parser deal with the original
    PreparedDocument out;
    out.data = xml::injectIntoHead(doc, headInjection);
    out.mimeType = wellFormed ? QByteArrayLiteral("application/xhtml+xml") : QByteArrayLiteral("text/html");
    return out;
}

QByteArray readerHeadInjection(const QString &userCss, const QString &assetBaseUrl)
{
    // The same <style> text must be valid both as XHTML (where '<' and '&'
    // are markup) and as HTML raw text (where entities are not decoded), so
    // these characters are simply dropped; generated CSS never needs them.
    QString safeCss = userCss;
    safeCss.remove(QLatin1Char('<'));
    safeCss.remove(QLatin1Char('&'));
    const QString base = xml::escape(assetBaseUrl);
    const QString html = QStringLiteral(
        "<link rel=\"stylesheet\" type=\"text/css\" href=\"%1reader.css\"/>"
        "<style id=\"yomu-user-css\" type=\"text/css\">%2</style>"
        "<script type=\"text/javascript\" src=\"%1qwebchannel.js\"></script>"
        "<script type=\"text/javascript\" src=\"%1reader.js\"></script>")
        .arg(base, safeCss);
    return html.toUtf8();
}

} // namespace yomu
