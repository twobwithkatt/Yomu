#pragma once

#include <QColor>
#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

namespace yomu {

struct ReaderTheme {
    QString id;
    QString name;           ///< English source name (translated in UI)
    QColor background;
    QColor foreground;
    QColor secondary;       ///< UI text on top of the page (page numbers...)
    QColor link;
    bool dark = false;
    bool forceColors = true; ///< override the book's text colors
};

QList<ReaderTheme> builtInThemes();
std::optional<ReaderTheme> themeById(const QString &id);

/// User-adjustable typography & layout. All values are clamped by clamped().
struct ReaderStyle {
    enum class Layout { Auto = 0, Single = 1, Double = 2 };

    QString themeId = QStringLiteral("original");
    QString fontFamily;           ///< empty = publisher default
    double fontSize = 19.0;       ///< CSS px
    double lineHeight = 1.55;
    int margin = 1;               ///< 0 narrow, 1 normal, 2 wide
    bool justify = true;
    bool hyphenate = true;
    bool boldText = false;
    Layout layout = Layout::Auto;

    static constexpr double MinFontSize = 12.0;
    static constexpr double MaxFontSize = 44.0;
    static constexpr double MinLineHeight = 1.0;
    static constexpr double MaxLineHeight = 2.4;

    ReaderStyle clamped() const;
    QJsonObject toJson() const;
    static ReaderStyle fromJson(const QJsonObject &o);
    bool operator==(const ReaderStyle &o) const = default;
};

/// Horizontal page margin in CSS px for a viewport width.
int horizontalMargin(const ReaderStyle &style, int viewportWidth);
/// Vertical page margin in CSS px for a viewport height.
int verticalMargin(const ReaderStyle &style, int viewportHeight);
/// Whether the viewport shows a two-page spread.
bool useTwoColumns(const ReaderStyle &style, int viewportWidth, int viewportHeight);

/// Makes a font family name safe to embed in CSS ("" if nothing remains).
QString sanitizeFontFamily(const QString &family);

/// User stylesheet injected after the book's own CSS.
QString buildReaderCss(const ReaderStyle &style, int viewportWidth, int viewportHeight);

} // namespace yomu
