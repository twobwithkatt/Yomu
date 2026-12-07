#include "EpubPaths.h"

#include <QHash>
#include <QStringList>
#include <QUrl>

namespace yomu::paths {

QString directoryOf(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? QString() : path.left(slash + 1);
}

QPair<QString, QString> splitFragment(const QString &href)
{
    const int hash = href.indexOf(QLatin1Char('#'));
    if (hash < 0)
        return {href, QString()};
    return {href.left(hash), href.mid(hash + 1)};
}

QString normalize(const QString &path)
{
    const QStringList parts = path.split(QLatin1Char('/'));
    QStringList out;
    for (const QString &part : parts) {
        if (part.isEmpty() || part == QLatin1String("."))
            continue;
        if (part == QLatin1String("..")) {
            if (!out.isEmpty())
                out.removeLast();
            continue;
        }
        out.append(part);
    }
    return out.join(QLatin1Char('/'));
}

bool isExternal(const QString &href)
{
    const int colon = href.indexOf(QLatin1Char(':'));
    if (colon <= 0)
        return false;
    const int slash = href.indexOf(QLatin1Char('/'));
    if (slash >= 0 && slash < colon)
        return false;
    // A scheme is letters/digits/+.- starting with a letter.
    const QString scheme = href.left(colon);
    if (!scheme.at(0).isLetter())
        return false;
    for (const QChar c : scheme) {
        if (!(c.isLetterOrNumber() || c == QLatin1Char('+') || c == QLatin1Char('-') || c == QLatin1Char('.')))
            return false;
    }
    return true;
}

QString resolve(const QString &basePath, const QString &href)
{
    if (href.isEmpty())
        return basePath;
    auto [file, fragment] = splitFragment(href);
    if (isExternal(file))
        return href;
    file = QUrl::fromPercentEncoding(file.toUtf8());
    QString joined;
    if (file.isEmpty())
        joined = basePath; // "#frag" refers to the same document
    else if (file.startsWith(QLatin1Char('/')))
        joined = file;
    else
        joined = directoryOf(basePath) + file;
    QString result = normalize(joined);
    if (!fragment.isEmpty())
        result += QLatin1Char('#') + fragment;
    return result;
}

QString mimeTypeForPath(const QString &path)
{
    static const QHash<QString, QString> types = {
        {QStringLiteral("xhtml"), QStringLiteral("application/xhtml+xml")},
        {QStringLiteral("xht"), QStringLiteral("application/xhtml+xml")},
        {QStringLiteral("html"), QStringLiteral("text/html")},
        {QStringLiteral("htm"), QStringLiteral("text/html")},
        {QStringLiteral("xml"), QStringLiteral("application/xml")},
        {QStringLiteral("opf"), QStringLiteral("application/oebps-package+xml")},
        {QStringLiteral("ncx"), QStringLiteral("application/x-dtbncx+xml")},
        {QStringLiteral("css"), QStringLiteral("text/css")},
        {QStringLiteral("js"), QStringLiteral("text/javascript")},
        {QStringLiteral("jpg"), QStringLiteral("image/jpeg")},
        {QStringLiteral("jpeg"), QStringLiteral("image/jpeg")},
        {QStringLiteral("png"), QStringLiteral("image/png")},
        {QStringLiteral("gif"), QStringLiteral("image/gif")},
        {QStringLiteral("webp"), QStringLiteral("image/webp")},
        {QStringLiteral("svg"), QStringLiteral("image/svg+xml")},
        {QStringLiteral("ttf"), QStringLiteral("font/ttf")},
        {QStringLiteral("otf"), QStringLiteral("font/otf")},
        {QStringLiteral("woff"), QStringLiteral("font/woff")},
        {QStringLiteral("woff2"), QStringLiteral("font/woff2")},
        {QStringLiteral("mp3"), QStringLiteral("audio/mpeg")},
        {QStringLiteral("mp4"), QStringLiteral("video/mp4")},
        {QStringLiteral("smil"), QStringLiteral("application/smil+xml")},
    };
    const int dot = path.lastIndexOf(QLatin1Char('.'));
    if (dot < 0)
        return QStringLiteral("application/octet-stream");
    return types.value(path.mid(dot + 1).toLower(), QStringLiteral("application/octet-stream"));
}

} // namespace yomu::paths
