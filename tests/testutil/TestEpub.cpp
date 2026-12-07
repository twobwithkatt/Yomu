#include "TestEpub.h"

#include <QBuffer>
#include <QFile>
#include <QImage>

#include <zlib.h>

#include <cstring>

namespace yomu::test {

namespace {

void put16(QByteArray &b, quint16 v)
{
    b.append(char(v & 0xff));
    b.append(char((v >> 8) & 0xff));
}

void put32(QByteArray &b, quint32 v)
{
    for (int i = 0; i < 4; ++i)
        b.append(char((v >> (8 * i)) & 0xff));
}

QByteArray deflateRaw(const QByteArray &in)
{
    z_stream zs;
    std::memset(&zs, 0, sizeof zs);
    deflateInit2(&zs, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
    QByteArray out;
    out.resize(int(deflateBound(&zs, uLong(in.size()))));
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    zs.avail_in = uInt(in.size());
    zs.next_out = reinterpret_cast<Bytef *>(out.data());
    zs.avail_out = uInt(out.size());
    deflate(&zs, Z_FINISH);
    out.resize(int(zs.total_out));
    deflateEnd(&zs);
    return out;
}

QString xmlEscape(const QString &s) { return s.toHtmlEscaped(); }

} // namespace

void ZipWriter::add(const QString &name, const QByteArray &data, bool deflate)
{
    m_items.append({name, data, deflate});
}

QByteArray ZipWriter::finish(const QByteArray &comment) const
{
    QByteArray out;
    QByteArray central;
    for (const auto &item : m_items) {
        const QByteArray name = item.name.toUtf8();
        const QByteArray payload = item.deflate ? deflateRaw(item.data) : item.data;
        const quint32 crc = quint32(crc32(0, reinterpret_cast<const Bytef *>(item.data.constData()), uInt(item.data.size())));
        const quint32 offset = quint32(out.size());
        const quint16 method = item.deflate ? 8 : 0;

        put32(out, 0x04034b50);
        put16(out, 20);
        put16(out, 0x0800); // UTF-8 names
        put16(out, method);
        put16(out, 0);
        put16(out, 0x21);
        put32(out, crc);
        put32(out, quint32(payload.size()));
        put32(out, quint32(item.data.size()));
        put16(out, quint16(name.size()));
        put16(out, 0);
        out += name;
        out += payload;

        put32(central, 0x02014b50);
        put16(central, 20);
        put16(central, 20);
        put16(central, 0x0800);
        put16(central, method);
        put16(central, 0);
        put16(central, 0x21);
        put32(central, crc);
        put32(central, quint32(payload.size()));
        put32(central, quint32(item.data.size()));
        put16(central, quint16(name.size()));
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, 0);
        put32(central, offset);
        central += name;
    }
    const quint32 cdOffset = quint32(out.size());
    out += central;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, quint16(m_items.size()));
    put16(out, quint16(m_items.size()));
    put32(out, quint32(central.size()));
    put32(out, cdOffset);
    put16(out, quint16(comment.size()));
    out += comment;
    return out;
}

bool ZipWriter::writeTo(const QString &path) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    return f.write(finish()) >= 0;
}

QByteArray xhtmlDocument(const QString &title, const QString &body)
{
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                          "<html xmlns=\"http://www.w3.org/1999/xhtml\" xmlns:epub=\"http://www.idpf.org/2007/ops\">\n"
                          "<head><title>%1</title><style>p{margin:0}</style></head>\n"
                          "<body>%2</body>\n</html>\n")
        .arg(xmlEscape(title), body)
        .toUtf8();
}

int EpubBuilder::chapter(const QString &title, const QString &bodyXhtml, const QString &fileName)
{
    Chapter c;
    c.title = title;
    c.file = fileName.isEmpty() ? QStringLiteral("text/ch%1.xhtml").arg(m_chapters.size() + 1) : fileName;
    c.body = bodyXhtml;
    m_chapters.append(c);
    return int(m_chapters.size()) - 1;
}

EpubBuilder &EpubBuilder::cover(const QByteArray &png, bool epub2Meta)
{
    m_cover = png;
    m_coverEpub2 = epub2Meta;
    return *this;
}

EpubBuilder &EpubBuilder::extraFile(const QString &path, const QByteArray &data, const QString &mediaType)
{
    m_extras.append({path, data, mediaType});
    return *this;
}

QByteArray EpubBuilder::tinyPng()
{
    QImage img(4, 6, QImage::Format_RGB32);
    img.fill(Qt::red);
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return bytes;
}

QByteArray EpubBuilder::build() const
{
    ZipWriter zip;
    zip.add(QStringLiteral("mimetype"), "application/epub+zip", false);
    const QString prefix = m_opfDir.isEmpty() ? QString() : m_opfDir + QLatin1Char('/');
    zip.add(QStringLiteral("META-INF/container.xml"),
            QStringLiteral("<?xml version=\"1.0\"?>\n"
                           "<container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">"
                           "<rootfiles><rootfile full-path=\"%1content.opf\" media-type=\"application/oebps-package+xml\"/>"
                           "</rootfiles></container>")
                .arg(prefix)
                .toUtf8());

    QString manifest;
    QString spine;
    QString navItems;
    QString ncxPoints;
    for (int i = 0; i < m_chapters.size(); ++i) {
        const auto &c = m_chapters.at(i);
        manifest += QStringLiteral("<item id=\"c%1\" href=\"%2\" media-type=\"application/xhtml+xml\"/>\n").arg(i).arg(c.file);
        spine += QStringLiteral("<itemref idref=\"c%1\"/>\n").arg(i);
        navItems += QStringLiteral("<li><a href=\"%1\">%2</a></li>\n").arg(c.file, xmlEscape(c.title));
        ncxPoints += QStringLiteral("<navPoint id=\"n%1\" playOrder=\"%2\"><navLabel><text>%3</text></navLabel>"
                                    "<content src=\"%4\"/></navPoint>\n")
                         .arg(i)
                         .arg(i + 1)
                         .arg(xmlEscape(c.title), c.file);
        zip.add(prefix + c.file, xhtmlDocument(c.title, c.body));
    }
    const bool nav = m_toc == TocKind::Nav || m_toc == TocKind::Both;
    const bool ncx = m_toc == TocKind::Ncx || m_toc == TocKind::Both;
    if (nav) {
        manifest += QStringLiteral("<item id=\"nav\" href=\"nav.xhtml\" media-type=\"application/xhtml+xml\" properties=\"nav\"/>\n");
        zip.add(prefix + QStringLiteral("nav.xhtml"),
                xhtmlDocument(QStringLiteral("Contents"),
                              QStringLiteral("<nav epub:type=\"toc\"><h1>Contents</h1><ol>%1</ol></nav>").arg(navItems)));
    }
    if (ncx) {
        manifest += QStringLiteral("<item id=\"ncx\" href=\"toc.ncx\" media-type=\"application/x-dtbncx+xml\"/>\n");
        zip.add(prefix + QStringLiteral("toc.ncx"),
                QStringLiteral("<?xml version=\"1.0\"?>\n<ncx xmlns=\"http://www.daisy.org/z3986/2005/ncx/\" version=\"2005-1\">"
                               "<docTitle><text>%1</text></docTitle><navMap>%2</navMap></ncx>")
                    .arg(xmlEscape(m_title), ncxPoints)
                    .toUtf8());
    }
    QString coverMeta;
    if (!m_cover.isEmpty()) {
        if (m_coverEpub2) {
            manifest += QStringLiteral("<item id=\"cover-img\" href=\"images/front.png\" media-type=\"image/png\"/>\n");
            coverMeta = QStringLiteral("<meta name=\"cover\" content=\"cover-img\"/>");
        } else {
            manifest += QStringLiteral("<item id=\"img1\" href=\"images/front.png\" media-type=\"image/png\" properties=\"cover-image\"/>\n");
        }
        zip.add(prefix + QStringLiteral("images/front.png"), m_cover, false);
    }
    for (int i = 0; i < m_extras.size(); ++i) {
        const auto &e = m_extras.at(i);
        if (!e.mediaType.isEmpty())
            manifest += QStringLiteral("<item id=\"x%1\" href=\"%2\" media-type=\"%3\"/>\n").arg(i).arg(e.path, e.mediaType);
        zip.add(prefix + e.path, e.data);
    }

    QString creators;
    for (const auto &a : m_authors)
        creators += QStringLiteral("<dc:creator>%1</dc:creator>").arg(xmlEscape(a));
    const QString opf =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                       "<package xmlns=\"http://www.idpf.org/2007/opf\" version=\"3.0\" unique-identifier=\"uid\">\n"
                       "<metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\">"
                       "<dc:identifier id=\"uid\">urn:uuid:1234</dc:identifier><dc:title>%1</dc:title>%2"
                       "<dc:language>%3</dc:language>%4</metadata>\n"
                       "<manifest>\n%5</manifest>\n<spine%6>\n%7</spine>\n</package>\n")
            .arg(xmlEscape(m_title), creators, m_language, coverMeta, manifest,
                 ncx ? QStringLiteral(" toc=\"ncx\"") : QString(), spine);
    zip.add(prefix + QStringLiteral("content.opf"), opf.toUtf8());
    return zip.finish();
}

bool EpubBuilder::writeTo(const QString &path) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    return f.write(build()) >= 0;
}

} // namespace yomu::test
