#include "EpubBook.h"

#include "EpubPaths.h"
#include "TextExtractor.h"
#include "util/XmlUtil.h"

#include <QFileInfo>
#include <QXmlStreamReader>

namespace yomu {

namespace {

const QString OpsNamespace = QStringLiteral("http://www.idpf.org/2007/ops");

QString attr(const QXmlStreamReader &r, const char *name)
{
    return r.attributes().value(QLatin1String(name)).toString();
}

bool hasToken(const QString &list, const QString &token)
{
    const auto parts = list.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return parts.contains(token);
}

bool isImage(const QString &mediaType) { return mediaType.startsWith(QLatin1String("image/")); }

QString firstImageIn(const QByteArray &xhtml, const QString &docPath)
{
    QXmlStreamReader r(xml::sanitizeEntities(xhtml));
    while (!r.atEnd()) {
        if (r.readNext() != QXmlStreamReader::StartElement)
            continue;
        if (r.name() == QLatin1String("img")) {
            const QString src = attr(r, "src");
            if (!src.isEmpty())
                return paths::splitFragment(paths::resolve(docPath, src)).first;
        } else if (r.name() == QLatin1String("image")) { // SVG <image xlink:href>
            QString href = r.attributes().value(QStringLiteral("http://www.w3.org/1999/xlink"), QStringLiteral("href")).toString();
            if (href.isEmpty())
                href = attr(r, "href");
            if (!href.isEmpty())
                return paths::splitFragment(paths::resolve(docPath, href)).first;
        }
    }
    return {};
}

} // namespace

EpubBook::EpubBook() = default;
EpubBook::~EpubBook() = default;

bool EpubBook::fail(const QString &message)
{
    m_error = message;
    m_open = false;
    return false;
}

bool EpubBook::open(const QString &filePath)
{
    m_filePath = filePath;
    if (!m_zip.open(filePath))
        return fail(m_zip.errorString());
    if (!parseContainer() || !parseOpf())
        return false;
    m_open = true;
    return true;
}

bool EpubBook::openData(const QByteArray &data)
{
    m_filePath.clear();
    if (!m_zip.openData(data))
        return fail(m_zip.errorString());
    if (!parseContainer() || !parseOpf())
        return false;
    m_open = true;
    return true;
}

std::optional<QByteArray> EpubBook::readFile(const QString &archivePath) const
{
    return m_zip.read(archivePath);
}

bool EpubBook::contains(const QString &archivePath) const { return m_zip.contains(archivePath); }

QString EpubBook::mediaType(const QString &archivePath) const
{
    const int idx = m_manifestByPath.value(archivePath, -1);
    if (idx >= 0 && !m_manifest.at(idx).mediaType.isEmpty())
        return m_manifest.at(idx).mediaType;
    return paths::mimeTypeForPath(archivePath);
}

bool EpubBook::parseContainer()
{
    const auto container = m_zip.read(QStringLiteral("META-INF/container.xml"));
    if (container) {
        QXmlStreamReader r(*container);
        while (!r.atEnd()) {
            if (r.readNext() == QXmlStreamReader::StartElement && r.name() == QLatin1String("rootfile")) {
                const QString fullPath = paths::normalize(attr(r, "full-path"));
                const QString type = attr(r, "media-type");
                if (!fullPath.isEmpty() && (type.isEmpty() || type == QLatin1String("application/oebps-package+xml"))) {
                    m_opfPath = fullPath;
                    break;
                }
            }
        }
    }
    if (m_opfPath.isEmpty() || !m_zip.contains(m_opfPath)) {
        // Broken container.xml: look for any OPF.
        m_opfPath.clear();
        for (const QString &name : m_zip.entries()) {
            if (name.endsWith(QLatin1String(".opf"), Qt::CaseInsensitive)) {
                m_opfPath = name;
                break;
            }
        }
    }
    if (m_opfPath.isEmpty())
        return fail(QStringLiteral("Not an EPUB: no package document found"));
    m_opfPath = m_zip.resolveName(m_opfPath).value_or(m_opfPath);
    return true;
}

bool EpubBook::parseOpf()
{
    const auto opf = m_zip.read(m_opfPath);
    if (!opf)
        return fail(QStringLiteral("Cannot read package document %1").arg(m_opfPath));

    m_meta = {};
    m_manifest.clear();
    m_manifestById.clear();
    m_manifestByPath.clear();
    m_spine.clear();
    m_spineByPath.clear();
    m_toc.clear();
    m_lengthsComputed = false;

    QString coverId;
    QString ncxId;
    QString guideCoverHref;
    QXmlStreamReader r(xml::sanitizeEntities(*opf));
    enum class Section { None, Metadata, Manifest, Spine, Guide } section = Section::None;
    while (!r.atEnd()) {
        const auto token = r.readNext();
        if (token == QXmlStreamReader::EndElement) {
            const auto n = r.name();
            if (n == QLatin1String("metadata") || n == QLatin1String("manifest") || n == QLatin1String("spine")
                || n == QLatin1String("guide"))
                section = Section::None;
            continue;
        }
        if (token != QXmlStreamReader::StartElement)
            continue;
        const QString name = r.name().toString();
        if (name == QLatin1String("metadata")) {
            section = Section::Metadata;
        } else if (name == QLatin1String("manifest")) {
            section = Section::Manifest;
        } else if (name == QLatin1String("spine")) {
            section = Section::Spine;
            ncxId = attr(r, "toc");
        } else if (name == QLatin1String("guide")) {
            section = Section::Guide;
        } else if (section == Section::Metadata) {
            if (name == QLatin1String("meta")) {
                if (attr(r, "name") == QLatin1String("cover"))
                    coverId = attr(r, "content");
                continue;
            }
            const QString text = r.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
            if (text.isEmpty())
                continue;
            if (name == QLatin1String("title") && m_meta.title.isEmpty())
                m_meta.title = text;
            else if (name == QLatin1String("creator"))
                m_meta.authors.append(text);
            else if (name == QLatin1String("language") && m_meta.language.isEmpty())
                m_meta.language = text;
            else if (name == QLatin1String("identifier") && m_meta.identifier.isEmpty())
                m_meta.identifier = text;
            else if (name == QLatin1String("publisher") && m_meta.publisher.isEmpty())
                m_meta.publisher = text;
            else if (name == QLatin1String("description") && m_meta.description.isEmpty())
                m_meta.description = text::stripTags(text);
            else if (name == QLatin1String("date") && m_meta.date.isEmpty())
                m_meta.date = text;
        } else if (section == Section::Manifest && name == QLatin1String("item")) {
            ManifestItem item;
            item.id = attr(r, "id");
            item.path = paths::splitFragment(paths::resolve(m_opfPath, attr(r, "href"))).first;
            item.path = m_zip.resolveName(item.path).value_or(item.path);
            item.mediaType = attr(r, "media-type");
            item.properties = attr(r, "properties");
            if (item.id.isEmpty() || item.path.isEmpty())
                continue;
            m_manifestById.insert(item.id, m_manifest.size());
            m_manifestByPath.insert(item.path, m_manifest.size());
            m_manifest.append(item);
        } else if (section == Section::Spine && name == QLatin1String("itemref")) {
            const QString idref = attr(r, "idref");
            const int idx = m_manifestById.value(idref, -1);
            if (idx < 0)
                continue;
            SpineItem s;
            s.idref = idref;
            s.path = m_manifest.at(idx).path;
            s.linear = attr(r, "linear") != QLatin1String("no");
            if (m_spineByPath.contains(s.path))
                continue;
            m_spineByPath.insert(s.path, m_spine.size());
            m_spine.append(s);
        } else if (section == Section::Guide && name == QLatin1String("reference")) {
            if (attr(r, "type").compare(QLatin1String("cover"), Qt::CaseInsensitive) == 0)
                guideCoverHref = paths::splitFragment(paths::resolve(m_opfPath, attr(r, "href"))).first;
        }
    }
    if (r.hasError() && m_manifest.isEmpty())
        return fail(QStringLiteral("Invalid package document: %1").arg(r.errorString()));
    if (m_spine.isEmpty())
        return fail(QStringLiteral("EPUB has no readable content (empty spine)"));

    if (m_meta.title.isEmpty())
        m_meta.title = QFileInfo(m_filePath).completeBaseName();

    // ---- Cover detection (EPUB3 property, EPUB2 meta, guide, heuristics) ----
    for (const auto &item : std::as_const(m_manifest)) {
        if (hasToken(item.properties, QStringLiteral("cover-image"))) {
            m_meta.coverPath = item.path;
            break;
        }
    }
    if (m_meta.coverPath.isEmpty() && !coverId.isEmpty()) {
        int idx = m_manifestById.value(coverId, -1);
        if (idx < 0) {
            // Some books put the href instead of the id in content="".
            const QString asPath = paths::resolve(m_opfPath, coverId);
            idx = m_manifestByPath.value(asPath, -1);
        }
        if (idx >= 0) {
            const auto &item = m_manifest.at(idx);
            if (isImage(item.mediaType)) {
                m_meta.coverPath = item.path;
            } else if (const auto doc = m_zip.read(item.path)) {
                m_meta.coverPath = firstImageIn(*doc, item.path);
            }
        }
    }
    if (m_meta.coverPath.isEmpty() && !guideCoverHref.isEmpty()) {
        if (const auto doc = m_zip.read(guideCoverHref))
            m_meta.coverPath = firstImageIn(*doc, guideCoverHref);
    }
    if (m_meta.coverPath.isEmpty()) {
        for (const auto &item : std::as_const(m_manifest)) {
            if (isImage(item.mediaType)
                && (item.id.contains(QLatin1String("cover"), Qt::CaseInsensitive)
                    || QFileInfo(item.path).fileName().contains(QLatin1String("cover"), Qt::CaseInsensitive))) {
                m_meta.coverPath = item.path;
                break;
            }
        }
    }
    if (!m_meta.coverPath.isEmpty() && !m_zip.contains(m_meta.coverPath))
        m_meta.coverPath.clear();

    // ---- Table of contents ----------------------------------------------------
    QString navPath;
    for (const auto &item : std::as_const(m_manifest)) {
        if (hasToken(item.properties, QStringLiteral("nav"))) {
            navPath = item.path;
            break;
        }
    }
    if (!navPath.isEmpty())
        parseNav(navPath);
    if (m_toc.isEmpty()) {
        QString ncxPath;
        if (!ncxId.isEmpty() && m_manifestById.contains(ncxId))
            ncxPath = m_manifest.at(m_manifestById.value(ncxId)).path;
        if (ncxPath.isEmpty()) {
            for (const auto &item : std::as_const(m_manifest)) {
                if (item.mediaType == QLatin1String("application/x-dtbncx+xml")) {
                    ncxPath = item.path;
                    break;
                }
            }
        }
        if (!ncxPath.isEmpty())
            parseNcx(ncxPath);
    }
    if (m_toc.isEmpty())
        buildFallbackToc();
    resolveTocSpine();
    return true;
}

void EpubBook::parseNav(const QString &navPath)
{
    const auto data = m_zip.read(navPath);
    if (!data)
        return;

    // Two passes: prefer <nav epub:type="toc">, otherwise first <nav>.
    for (int pass = 0; pass < 2 && m_toc.isEmpty(); ++pass) {
        QXmlStreamReader r(xml::sanitizeEntities(*data));
        int navDepth = 0;     // nesting of elements inside the chosen nav
        bool inToc = false;
        bool done = false;
        int olDepth = 0;
        while (!r.atEnd() && !done) {
            const auto token = r.readNext();
            if (token == QXmlStreamReader::StartElement) {
                const auto name = r.name();
                if (!inToc) {
                    if (name == QLatin1String("nav")) {
                        const QString type = r.attributes().value(OpsNamespace, QStringLiteral("type")).toString()
                            + QLatin1Char(' ') + attr(r, "epub:type") + QLatin1Char(' ') + attr(r, "role");
                        const bool isToc = hasToken(type, QStringLiteral("toc")) || hasToken(type, QStringLiteral("doc-toc"));
                        if (isToc || pass == 1) {
                            inToc = true;
                            navDepth = 1;
                        }
                    }
                    continue;
                }
                ++navDepth;
                if (name == QLatin1String("ol") || name == QLatin1String("ul")) {
                    ++olDepth;
                } else if (name == QLatin1String("a") || name == QLatin1String("span")) {
                    const QString href = attr(r, "href");
                    const QString title = r.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
                    --navDepth; // readElementText consumed the end tag
                    if (title.isEmpty() && href.isEmpty())
                        continue;
                    TocEntry e;
                    e.title = title;
                    if (!href.isEmpty()) {
                        const auto [p, frag] = paths::splitFragment(paths::resolve(navPath, href));
                        e.path = m_zip.resolveName(p).value_or(p);
                        e.fragment = frag;
                    }
                    e.depth = qMax(0, olDepth - 1);
                    m_toc.append(e);
                }
            } else if (token == QXmlStreamReader::EndElement && inToc) {
                const auto name = r.name();
                if (name == QLatin1String("ol") || name == QLatin1String("ul"))
                    --olDepth;
                if (--navDepth == 0)
                    done = true;
            }
        }
    }
}

void EpubBook::parseNcx(const QString &ncxPath)
{
    const auto data = m_zip.read(ncxPath);
    if (!data)
        return;
    QXmlStreamReader r(xml::sanitizeEntities(*data));
    int depth = 0;
    bool inNavMap = false;
    QString pendingTitle;
    while (!r.atEnd()) {
        const auto token = r.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const auto name = r.name();
            if (name == QLatin1String("navMap")) {
                inNavMap = true;
            } else if (!inNavMap) {
                continue;
            } else if (name == QLatin1String("navPoint")) {
                ++depth;
                pendingTitle.clear();
            } else if (name == QLatin1String("text") && pendingTitle.isEmpty()) {
                pendingTitle = r.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
            } else if (name == QLatin1String("content")) {
                TocEntry e;
                e.title = pendingTitle;
                const auto [p, frag] = paths::splitFragment(paths::resolve(ncxPath, attr(r, "src")));
                e.path = m_zip.resolveName(p).value_or(p);
                e.fragment = frag;
                e.depth = qMax(0, depth - 1);
                m_toc.append(e);
                pendingTitle.clear();
            }
        } else if (token == QXmlStreamReader::EndElement) {
            const auto name = r.name();
            if (name == QLatin1String("navPoint"))
                --depth;
            else if (name == QLatin1String("navMap"))
                inNavMap = false;
        }
    }
}

void EpubBook::buildFallbackToc()
{
    for (const auto &s : std::as_const(m_spine)) {
        if (!s.linear)
            continue;
        TocEntry e;
        e.title = QFileInfo(s.path).completeBaseName();
        e.path = s.path;
        m_toc.append(e);
    }
}

void EpubBook::resolveTocSpine()
{
    // Entries without href (section headings) inherit the next entry's target.
    for (int i = m_toc.size() - 1; i >= 0; --i) {
        auto &e = m_toc[i];
        if (e.path.isEmpty() && i + 1 < m_toc.size()) {
            e.path = m_toc.at(i + 1).path;
            e.fragment = m_toc.at(i + 1).fragment;
        }
        e.spineIndex = spineIndexOf(e.path);
    }
}

int EpubBook::spineIndexOf(const QString &path) const
{
    const QString p = paths::splitFragment(path).first;
    auto idx = m_spineByPath.value(p, -1);
    if (idx < 0) {
        if (const auto resolved = m_zip.resolveName(p))
            idx = m_spineByPath.value(*resolved, -1);
    }
    return idx;
}

QString EpubBook::chapterTitle(int spineIndex) const
{
    QString best;
    int bestSpine = -1;
    for (const auto &e : m_toc) {
        if (e.spineIndex == spineIndex)
            return e.title;
        if (e.spineIndex >= 0 && e.spineIndex < spineIndex && e.spineIndex > bestSpine) {
            bestSpine = e.spineIndex;
            best = e.title;
        }
    }
    return best;
}

std::optional<QByteArray> EpubBook::coverImage() const
{
    if (m_meta.coverPath.isEmpty())
        return std::nullopt;
    return m_zip.read(m_meta.coverPath);
}

const QList<int> &EpubBook::chapterLengths() const
{
    if (!m_lengthsComputed) {
        m_chapterLengths.clear();
        for (const auto &s : m_spine) {
            const auto data = m_zip.read(s.path);
            m_chapterLengths.append(data ? int(text::visibleText(*data).size()) : 0);
        }
        m_lengthsComputed = true;
    }
    return m_chapterLengths;
}

double EpubBook::fractionFor(int spineIndex, int charOffset) const
{
    const auto &lengths = chapterLengths();
    if (lengths.isEmpty())
        return 0.0;
    spineIndex = qBound(0, spineIndex, int(lengths.size()) - 1);
    qint64 total = 0;
    qint64 before = 0;
    for (int i = 0; i < lengths.size(); ++i) {
        if (i < spineIndex)
            before += lengths.at(i);
        total += lengths.at(i);
    }
    if (total <= 0)
        return double(spineIndex) / double(lengths.size());
    const qint64 within = qBound(qint64(0), qint64(charOffset), qint64(lengths.at(spineIndex)));
    return qBound(0.0, double(before + within) / double(total), 1.0);
}

QPair<int, int> EpubBook::positionFor(double fraction) const
{
    const auto &lengths = chapterLengths();
    if (lengths.isEmpty())
        return {0, 0};
    fraction = qBound(0.0, fraction, 1.0);
    qint64 total = 0;
    for (int l : lengths)
        total += l;
    if (total <= 0)
        return {qMin(int(fraction * lengths.size()), int(lengths.size()) - 1), 0};
    qint64 target = qint64(fraction * double(total));
    for (int i = 0; i < lengths.size(); ++i) {
        if (target < lengths.at(i) || i == lengths.size() - 1)
            return {i, int(qMin<qint64>(target, lengths.at(i)))};
        target -= lengths.at(i);
    }
    return {int(lengths.size()) - 1, 0};
}

} // namespace yomu
