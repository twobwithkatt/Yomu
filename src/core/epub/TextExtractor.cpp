#include "TextExtractor.h"

#include "util/XmlUtil.h"

#include <QList>
#include <QRegularExpression>
#include <QTextDocumentFragment>
#include <QXmlStreamReader>

namespace yomu::text {

namespace {

bool isSkippedElement(QStringView localName)
{
    return localName.compare(QLatin1String("script"), Qt::CaseInsensitive) == 0
        || localName.compare(QLatin1String("style"), Qt::CaseInsensitive) == 0
        || localName.compare(QLatin1String("head"), Qt::CaseInsensitive) == 0;
}

} // namespace

QString visibleText(const QByteArray &xhtml)
{
    const QByteArray clean = xml::sanitizeEntities(xhtml);
    QXmlStreamReader reader(clean);
    QString out;
    int bodyDepth = 0;   // >0 while inside <body>
    int skipDepth = 0;   // >0 while inside script/style
    bool sawBody = false;
    while (!reader.atEnd()) {
        switch (reader.readNext()) {
        case QXmlStreamReader::StartElement:
            if (reader.name().compare(QLatin1String("body"), Qt::CaseInsensitive) == 0) {
                sawBody = true;
                ++bodyDepth;
            } else if (bodyDepth > 0 && (skipDepth > 0 || isSkippedElement(reader.name()))) {
                ++skipDepth;
            }
            break;
        case QXmlStreamReader::EndElement:
            if (reader.name().compare(QLatin1String("body"), Qt::CaseInsensitive) == 0) {
                --bodyDepth;
            } else if (skipDepth > 0) {
                --skipDepth;
            }
            break;
        case QXmlStreamReader::Characters:
            if (bodyDepth > 0 && skipDepth == 0)
                out += reader.text();
            break;
        default:
            break;
        }
    }
    if (reader.hasError() || !sawBody)
        return visibleTextLenient(xhtml);
    return out;
}

QString visibleTextLenient(const QByteArray &html)
{
    QString s = QString::fromUtf8(html);
    static const QRegularExpression bodyStart(QStringLiteral("<body[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression bodyEnd(QStringLiteral("</body\\s*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression scripts(
        QStringLiteral("<(script|style)[^>]*>.*?</\\1\\s*>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression comments(QStringLiteral("<!--.*?-->"),
                                             QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));

    const auto start = bodyStart.match(s);
    if (start.hasMatch())
        s = s.mid(start.capturedEnd());
    const auto end = bodyEnd.match(s);
    if (end.hasMatch())
        s = s.left(end.capturedStart());
    s.remove(comments);
    s.remove(scripts);
    s.remove(tags);
    // Decode entities through the XML sanitizer + a tiny reader.
    const QByteArray wrapped = "<x>" + xml::sanitizeEntities(s.toUtf8()) + "</x>";
    QXmlStreamReader r(wrapped);
    QString decoded;
    while (!r.atEnd()) {
        if (r.readNext() == QXmlStreamReader::Characters)
            decoded += r.text();
    }
    return r.hasError() ? s : decoded;
}

QString fold(const QString &input, QList<int> *map)
{
    QString out;
    out.reserve(input.size());
    if (map) {
        map->clear();
        map->reserve(input.size());
    }
    for (int i = 0; i < input.size(); ++i) {
        const QChar c = input.at(i);
        if (c == QChar(0x0111) || c == QChar(0x0110)) { // đ Đ
            out.append(QLatin1Char('d'));
            if (map)
                map->append(i);
            continue;
        }
        if (c.isHighSurrogate() || c.isLowSurrogate()) {
            out.append(c);
            if (map)
                map->append(i);
            continue;
        }
        const QString decomposed = c.decomposition().isEmpty() ? QString(c) : QString(c).normalized(QString::NormalizationForm_D);
        for (const QChar d : decomposed) {
            const auto cat = d.category();
            if (cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining || cat == QChar::Mark_Enclosing)
                continue;
            out.append(d.toLower());
            if (map)
                map->append(i);
        }
    }
    return out;
}

QString stripTags(const QString &html)
{
    if (!html.contains(QLatin1Char('<')) && !html.contains(QLatin1Char('&')))
        return html.trimmed();
    return QTextDocumentFragment::fromHtml(html).toPlainText().trimmed();
}

} // namespace yomu::text
