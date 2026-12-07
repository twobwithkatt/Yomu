#include "ContentRegistry.h"

#include "ChapterDocument.h"
#include "epub/EpubBook.h"
#include "epub/EpubPaths.h"

#include <QFile>
#include <QRegularExpression>

namespace yomu {

ContentRegistry &ContentRegistry::instance()
{
    static ContentRegistry registry;
    return registry;
}

QUrl ContentRegistry::urlFor(const QString &bookKey, const QString &archivePath, const QString &fragment)
{
    QUrl url;
    url.setScheme(scheme());
    url.setHost(host());
    url.setPath(QLatin1Char('/') + bookKey + QLatin1Char('/') + archivePath);
    if (!fragment.isEmpty())
        url.setFragment(fragment);
    return url;
}

ContentRegistry::Parsed ContentRegistry::parse(const QUrl &url)
{
    Parsed p;
    if (url.scheme() != scheme() || url.host() != host())
        return p;
    const QString path = url.path(QUrl::FullyDecoded);
    if (!path.startsWith(QLatin1Char('/')))
        return p;
    const int slash = path.indexOf(QLatin1Char('/'), 1);
    if (slash < 0)
        return p;
    p.bookKey = path.mid(1, slash - 1);
    p.path = paths::normalize(path.mid(slash + 1));
    p.fragment = url.fragment(QUrl::FullyDecoded);
    return p;
}

void ContentRegistry::registerBook(const QString &key, std::shared_ptr<const EpubBook> book)
{
    m_books.insert(key, std::move(book));
}

void ContentRegistry::unregisterBook(const QString &key) { m_books.remove(key); }

ContentRegistry::Response ContentRegistry::fetchAsset(const QString &name) const
{
    static const QRegularExpression safe(QStringLiteral("^[a-zA-Z0-9_.-]+$"));
    Response r;
    if (!safe.match(name).hasMatch() || name.startsWith(QLatin1Char('.')))
        return r;
    const QString path = name == QLatin1String("qwebchannel.js") ? QStringLiteral(":/qtwebchannel/qwebchannel.js")
                                                                  : m_assetDir + QLatin1Char('/') + name;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return r;
    r.status = 200;
    r.data = f.readAll();
    r.mimeType = paths::mimeTypeForPath(name).toUtf8();
    return r;
}

ContentRegistry::Response ContentRegistry::fetch(const QUrl &url) const
{
    Response r;
    const Parsed p = parse(url);
    if (p.bookKey.isEmpty())
        return r;
    if (p.bookKey == QLatin1String("_app"))
        return fetchAsset(p.path);

    const auto it = m_books.constFind(p.bookKey);
    if (it == m_books.constEnd()) {
        r.status = 403; // book not open in a reader
        return r;
    }
    const EpubBook &book = **it;
    const auto data = book.readFile(p.path);
    if (!data)
        return r;
    const QString mediaType = book.mediaType(p.path);
    r.status = 200;
    if (book.spineIndexOf(p.path) >= 0) {
        const auto prepared = prepareChapterDocument(*data, mediaType, readerHeadInjection(m_userCss, assetBase()));
        r.data = prepared.data;
        r.mimeType = prepared.mimeType;
    } else {
        // Documents that could be embedded via <iframe>/<object> must not run scripts either.
        const bool scriptable = mediaType.contains(QLatin1String("html")) || mediaType.contains(QLatin1String("svg"))
                             || mediaType.contains(QLatin1String("xml"));
        r.data = scriptable ? stripScripts(*data) : *data;
        r.mimeType = mediaType.toUtf8();
    }
    return r;
}

} // namespace yomu
