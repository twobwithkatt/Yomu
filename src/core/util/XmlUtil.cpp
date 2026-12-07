#include "XmlUtil.h"

#include <QHash>
#include <QRegularExpression>
#include <QXmlStreamReader>

namespace yomu::xml {

namespace {

const QHash<QByteArray, int> &htmlEntities()
{
    static const QHash<QByteArray, int> table = {
        {"nbsp", 160},   {"iexcl", 161},  {"cent", 162},   {"pound", 163},  {"curren", 164},
        {"yen", 165},    {"brvbar", 166}, {"sect", 167},   {"uml", 168},    {"copy", 169},
        {"ordf", 170},   {"laquo", 171},  {"not", 172},    {"shy", 173},    {"reg", 174},
        {"macr", 175},   {"deg", 176},    {"plusmn", 177}, {"sup2", 178},   {"sup3", 179},
        {"acute", 180},  {"micro", 181},  {"para", 182},   {"middot", 183}, {"cedil", 184},
        {"sup1", 185},   {"ordm", 186},   {"raquo", 187},  {"frac14", 188}, {"frac12", 189},
        {"frac34", 190}, {"iquest", 191}, {"Agrave", 192}, {"Aacute", 193}, {"Acirc", 194},
        {"Atilde", 195}, {"Auml", 196},   {"Aring", 197},  {"AElig", 198},  {"Ccedil", 199},
        {"Egrave", 200}, {"Eacute", 201}, {"Ecirc", 202},  {"Euml", 203},   {"Igrave", 204},
        {"Iacute", 205}, {"Icirc", 206},  {"Iuml", 207},   {"ETH", 208},    {"Ntilde", 209},
        {"Ograve", 210}, {"Oacute", 211}, {"Ocirc", 212},  {"Otilde", 213}, {"Ouml", 214},
        {"times", 215},  {"Oslash", 216}, {"Ugrave", 217}, {"Uacute", 218}, {"Ucirc", 219},
        {"Uuml", 220},   {"Yacute", 221}, {"THORN", 222},  {"szlig", 223},  {"agrave", 224},
        {"aacute", 225}, {"acirc", 226},  {"atilde", 227}, {"auml", 228},   {"aring", 229},
        {"aelig", 230},  {"ccedil", 231}, {"egrave", 232}, {"eacute", 233}, {"ecirc", 234},
        {"euml", 235},   {"igrave", 236}, {"iacute", 237}, {"icirc", 238},  {"iuml", 239},
        {"eth", 240},    {"ntilde", 241}, {"ograve", 242}, {"oacute", 243}, {"ocirc", 244},
        {"otilde", 245}, {"ouml", 246},   {"divide", 247}, {"oslash", 248}, {"ugrave", 249},
        {"uacute", 250}, {"ucirc", 251},  {"uuml", 252},   {"yacute", 253}, {"thorn", 254},
        {"yuml", 255},   {"OElig", 338},  {"oelig", 339},  {"Scaron", 352}, {"scaron", 353},
        {"Yuml", 376},   {"fnof", 402},   {"circ", 710},   {"tilde", 732},  {"ensp", 8194},
        {"emsp", 8195},  {"thinsp", 8201}, {"zwnj", 8204}, {"zwj", 8205},   {"lrm", 8206},
        {"rlm", 8207},   {"ndash", 8211}, {"mdash", 8212}, {"lsquo", 8216}, {"rsquo", 8217},
        {"sbquo", 8218}, {"ldquo", 8220}, {"rdquo", 8221}, {"bdquo", 8222}, {"dagger", 8224},
        {"Dagger", 8225}, {"bull", 8226}, {"hellip", 8230}, {"permil", 8240}, {"prime", 8242},
        {"Prime", 8243}, {"lsaquo", 8249}, {"rsaquo", 8250}, {"oline", 8254}, {"euro", 8364},
        {"trade", 8482}, {"larr", 8592}, {"uarr", 8593},   {"rarr", 8594},  {"darr", 8595},
        {"harr", 8596},  {"minus", 8722}, {"le", 8804},    {"ge", 8805},    {"ne", 8800},
        {"infin", 8734}, {"asymp", 8776}, {"loz", 9674},   {"spades", 9824}, {"clubs", 9827},
        {"hearts", 9829}, {"diams", 9830}, {"alpha", 945}, {"beta", 946},   {"gamma", 947},
        {"delta", 948},  {"pi", 960},     {"sigma", 963},  {"omega", 969},  {"Omega", 937},
    };
    return table;
}

bool isNameChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

} // namespace

QByteArray sanitizeEntities(const QByteArray &input)
{
    if (!input.contains('&'))
        return input;
    QByteArray out;
    out.reserve(input.size() + 64);
    const int n = input.size();
    for (int i = 0; i < n; ++i) {
        const char c = input.at(i);
        if (c != '&') {
            out.append(c);
            continue;
        }
        // Numeric reference: keep as is.
        if (i + 1 < n && input.at(i + 1) == '#') {
            out.append(c);
            continue;
        }
        int j = i + 1;
        while (j < n && j - i <= 32 && isNameChar(input.at(j)))
            ++j;
        const QByteArray name = input.mid(i + 1, j - i - 1);
        const bool terminated = j < n && input.at(j) == ';';
        if (terminated && (name == "amp" || name == "lt" || name == "gt" || name == "quot" || name == "apos")) {
            out.append(input.constData() + i, j - i + 1);
            i = j;
            continue;
        }
        if (terminated && htmlEntities().contains(name)) {
            out.append("&#" + QByteArray::number(htmlEntities().value(name)) + ';');
            i = j;
            continue;
        }
        // Stray ampersand or unknown entity: escape it.
        out.append("&amp;");
    }
    return out;
}

bool isWellFormed(const QByteArray &data)
{
    QXmlStreamReader reader(data);
    while (!reader.atEnd())
        reader.readNext();
    return !reader.hasError();
}

QByteArray injectIntoHead(const QByteArray &document, const QByteArray &snippet)
{
    static const QRegularExpression headClose(QStringLiteral("</(?:[a-zA-Z0-9]+:)?head\\s*>"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression htmlOpen(QStringLiteral("<(?:[a-zA-Z0-9]+:)?html(?:\\s[^>]*)?>"),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression headEmpty(QStringLiteral("<(?:[a-zA-Z0-9]+:)?head(?:\\s[^>]*)?/>"),
                                              QRegularExpression::CaseInsensitiveOption);

    // Work on Latin-1 view so byte offsets match exactly (tags are ASCII).
    const QString view = QString::fromLatin1(document);
    auto m = headClose.match(view);
    if (m.hasMatch()) {
        QByteArray out = document;
        out.insert(m.capturedStart(), snippet);
        return out;
    }
    m = headEmpty.match(view);
    if (m.hasMatch()) {
        QByteArray out = document;
        out.replace(m.capturedStart(), m.capturedLength(), "<head>" + snippet + "</head>");
        return out;
    }
    m = htmlOpen.match(view);
    if (m.hasMatch()) {
        QByteArray out = document;
        out.insert(m.capturedEnd(), "<head>" + snippet + "</head>");
        return out;
    }
    return snippet + document;
}

QString escape(const QString &text)
{
    QString out = text.toHtmlEscaped();
    return out;
}

} // namespace yomu::xml
