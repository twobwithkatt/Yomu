#include "ReaderStyle.h"

#include <cmath>

namespace yomu {

namespace {

QString css(const QColor &c) { return c.name(QColor::HexRgb); }

QColor rgb(quint32 value) { return QColor::fromRgb(QRgb(value)); }

QString num(double v)
{
    QString s = QString::number(v, 'f', 3);
    while (s.contains(QLatin1Char('.')) && (s.endsWith(QLatin1Char('0')) || s.endsWith(QLatin1Char('.'))))
        s.chop(1);
    return s;
}

} // namespace

QList<ReaderTheme> builtInThemes()
{
    // Colors are tuned for long-form reading; contrast ratios are >= 7:1
    // except the deliberately soft "Quiet" theme (>= 4.5:1).
    return {
        {QStringLiteral("original"), QStringLiteral("Original"), rgb(0xFFFFFF), rgb(0x1D1D1F), rgb(0x66666B),
         rgb(0x0A63C9), false, false},
        {QStringLiteral("paper"), QStringLiteral("Paper"), rgb(0xF8F1E3), rgb(0x4F3B28), rgb(0x725F4B),
         rgb(0x8A4B12), false, true},
        {QStringLiteral("calm"), QStringLiteral("Calm"), rgb(0xEFE3CE), rgb(0x38291A), rgb(0x6D5A44),
         rgb(0x7A3F0E), false, true},
        {QStringLiteral("focus"), QStringLiteral("Focus"), rgb(0xFFFCF4), rgb(0x111111), rgb(0x666157),
         rgb(0x1F5FAD), false, true},
        {QStringLiteral("quiet"), QStringLiteral("Quiet"), rgb(0x4A4A4E), rgb(0xD5D5D7), rgb(0xC8C8CC),
         rgb(0xA9CBFF), true, true},
        {QStringLiteral("night"), QStringLiteral("Night"), rgb(0x1C1C1E), rgb(0xE3E3E8), rgb(0xA8A8AE),
         rgb(0x6FB1FF), true, true},
        {QStringLiteral("oled"), QStringLiteral("Black"), rgb(0x000000), rgb(0xC9C9CE), rgb(0x929297),
         rgb(0x6FB1FF), true, true},
    };
}

std::optional<ReaderTheme> themeById(const QString &id)
{
    for (const auto &t : builtInThemes()) {
        if (t.id == id)
            return t;
    }
    return std::nullopt;
}

ReaderStyle ReaderStyle::clamped() const
{
    ReaderStyle s = *this;
    if (!themeById(s.themeId))
        s.themeId = QStringLiteral("original");
    if (!std::isfinite(s.fontSize))
        s.fontSize = 19.0;
    if (!std::isfinite(s.lineHeight))
        s.lineHeight = 1.55;
    s.fontSize = qBound(MinFontSize, s.fontSize, MaxFontSize);
    s.lineHeight = qBound(MinLineHeight, s.lineHeight, MaxLineHeight);
    s.margin = qBound(0, s.margin, 2);
    s.fontFamily = sanitizeFontFamily(s.fontFamily);
    if (int(s.layout) < 0 || int(s.layout) > 2)
        s.layout = Layout::Auto;
    return s;
}

QJsonObject ReaderStyle::toJson() const
{
    return {{QStringLiteral("theme"), themeId},
            {QStringLiteral("fontFamily"), fontFamily},
            {QStringLiteral("fontSize"), fontSize},
            {QStringLiteral("lineHeight"), lineHeight},
            {QStringLiteral("margin"), margin},
            {QStringLiteral("justify"), justify},
            {QStringLiteral("hyphenate"), hyphenate},
            {QStringLiteral("boldText"), boldText},
            {QStringLiteral("layout"), int(layout)}};
}

ReaderStyle ReaderStyle::fromJson(const QJsonObject &o)
{
    ReaderStyle s;
    s.themeId = o.value(QStringLiteral("theme")).toString(s.themeId);
    s.fontFamily = o.value(QStringLiteral("fontFamily")).toString();
    s.fontSize = o.value(QStringLiteral("fontSize")).toDouble(s.fontSize);
    s.lineHeight = o.value(QStringLiteral("lineHeight")).toDouble(s.lineHeight);
    s.margin = o.value(QStringLiteral("margin")).toInt(s.margin);
    s.justify = o.value(QStringLiteral("justify")).toBool(s.justify);
    s.hyphenate = o.value(QStringLiteral("hyphenate")).toBool(s.hyphenate);
    s.boldText = o.value(QStringLiteral("boldText")).toBool(s.boldText);
    s.layout = Layout(o.value(QStringLiteral("layout")).toInt(0));
    return s.clamped();
}

int horizontalMargin(const ReaderStyle &style, int viewportWidth)
{
    static constexpr double factors[] = {0.035, 0.06, 0.10};
    static constexpr int minimums[] = {16, 28, 44};
    const int m = qBound(0, style.margin, 2);
    return qMax(minimums[m], int(std::lround(viewportWidth * factors[m])));
}

int verticalMargin(const ReaderStyle &style, int viewportHeight)
{
    static constexpr double factors[] = {0.04, 0.06, 0.08};
    const int m = qBound(0, style.margin, 2);
    return qMax(24, int(std::lround(viewportHeight * factors[m])));
}

int columnGap(int viewportWidth)
{
    return qBound(48, int(std::lround(viewportWidth * 0.045)), 110);
}

bool useTwoColumns(const ReaderStyle &style, int viewportWidth, int viewportHeight)
{
    const ReaderStyle s = style.clamped();
    // Width each page of a spread would get, in multiples of the font size.
    const double column = (viewportWidth - 2.0 * horizontalMargin(s, viewportWidth) - columnGap(viewportWidth)) / 2.0;
    const double ems = column / s.fontSize;
    switch (s.layout) {
    case ReaderStyle::Layout::Single:
        return false;
    case ReaderStyle::Layout::Double:
        return ems >= 12.0; // forced, unless pages become absurdly narrow
    case ReaderStyle::Layout::Auto:
        break;
    }
    // A spread only on landscape windows where each page keeps a comfortable measure:
    // larger text therefore falls back to a single column.
    return viewportWidth >= 1100 && viewportWidth > viewportHeight * 1.15 && ems >= 30.0;
}

PageLayout pageLayout(const ReaderStyle &style, int viewportWidth, int viewportHeight)
{
    const ReaderStyle s = style.clamped();
    PageLayout l;
    l.twoColumns = useTwoColumns(s, viewportWidth, viewportHeight);
    l.marginY = verticalMargin(s, viewportHeight);
    const int outer = horizontalMargin(s, viewportWidth);
    if (l.twoColumns) {
        // CSS columns force "gap == 2 x in-page margin"; keep the gap moderate and
        // put the rest of the outer margin outside the web view.
        l.marginX = columnGap(viewportWidth) / 2;
        l.sidePadding = qMax(0, outer - l.marginX);
    } else {
        l.marginX = outer;
        // Cap the line length (~ 40em, about 70-80 characters) on wide windows.
        const int measure = int(std::lround(s.fontSize * 40.0));
        l.sidePadding = qMax(0, (viewportWidth - 2 * outer - measure) / 2);
    }
    return l;
}

QString sanitizeFontFamily(const QString &family)
{
    QString out;
    for (const QChar c : family) {
        if (c == QLatin1Char('"') || c == QLatin1Char('\'') || c == QLatin1Char('\\') || c == QLatin1Char(';')
            || c == QLatin1Char('{') || c == QLatin1Char('}') || c == QLatin1Char('<') || c == QLatin1Char('>')
            || c.category() == QChar::Other_Control)
            continue;
        out.append(c);
    }
    return out.simplified();
}

QString buildReaderCss(const ReaderStyle &input, int viewportWidth, int viewportHeight)
{
    const ReaderStyle s = input.clamped();
    const ReaderTheme t = themeById(s.themeId).value_or(builtInThemes().first());
    const PageLayout layout = pageLayout(s, viewportWidth, viewportHeight);
    const int mx = layout.marginX;
    const int my = layout.marginY;
    const bool two = layout.twoColumns;

    QString out;
    out += QStringLiteral(":root{--yomu-bg:%1;--yomu-fg:%2;--yomu-link:%3;--yomu-margin-x:%4px;--yomu-margin-y:%5px;"
                          "--yomu-columns:%6;--yomu-hl-alpha:%7;color-scheme:%8;}\n")
               .arg(css(t.background), css(t.foreground), css(t.link))
               .arg(mx)
               .arg(my)
               .arg(two ? 2 : 1)
               .arg(t.dark ? QStringLiteral("0.38") : QStringLiteral("0.45"))
               .arg(t.dark ? QStringLiteral("dark") : QStringLiteral("light"));
    out += QStringLiteral("html{background:%1 !important;font-size:%2px !important;}\n").arg(css(t.background), num(s.fontSize));
    out += QStringLiteral("body{font-size:1rem !important;line-height:%1 !important;background:transparent !important;")
               .arg(num(s.lineHeight));
    if (t.forceColors)
        out += QStringLiteral("color:%1 !important;").arg(css(t.foreground));
    if (s.boldText)
        out += QStringLiteral("font-weight:600 !important;");
    if (!s.fontFamily.isEmpty())
        out += QStringLiteral("font-family:\"%1\" !important;").arg(s.fontFamily);
    out += QStringLiteral("}\n");
    out += QStringLiteral("p,li,blockquote,dd,dt,figcaption{line-height:%1 !important;}\n").arg(num(s.lineHeight));
    if (!s.fontFamily.isEmpty())
        out += QStringLiteral("body *:not(pre):not(code):not(kbd):not(samp):not(tt):not(math):not(svg){font-family:inherit !important;}\n");
    if (s.boldText)
        out += QStringLiteral("body *{font-weight:inherit;}\nb,strong,h1,h2,h3,h4,h5,h6{font-weight:800 !important;}\n");
    if (s.justify)
        out += QStringLiteral("p{text-align:justify !important;}\n");
    else
        out += QStringLiteral("p{text-align:start !important;}\n");
    if (s.hyphenate)
        out += QStringLiteral("p,li{-webkit-hyphens:auto !important;hyphens:auto !important;}\n");
    else
        out += QStringLiteral("p,li{-webkit-hyphens:manual !important;hyphens:manual !important;}\n");
    if (t.forceColors) {
        out += QStringLiteral("body *{color:inherit !important;border-color:currentColor;}\n");
        out += QStringLiteral("a,a *{color:%1 !important;}\n").arg(css(t.link));
    }
    if (t.dark) {
        out += QStringLiteral("body *:not(img):not(svg):not(image):not(.yomu-hl){background-color:transparent !important;}\n");
        out += QStringLiteral("img,svg image{filter:brightness(0.88);}\n");
    }
    out += QStringLiteral("::selection{background:%1;}\n")
               .arg(t.dark ? QStringLiteral("rgba(120,170,255,0.40)") : QStringLiteral("rgba(10,99,201,0.22)"));
    return out;
}

} // namespace yomu
