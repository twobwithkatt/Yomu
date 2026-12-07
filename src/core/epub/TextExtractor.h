#pragma once

#include <QByteArray>
#include <QString>

namespace yomu::text {

/// Visible text of an (X)HTML chapter: the concatenation of all text nodes
/// inside <body>, skipping <script>, <style> and <head>. Whitespace is kept
/// verbatim so character offsets match a browser DOM TreeWalker over the
/// same document (see web/reader.js `textNodes()`).
/// Malformed documents fall back to a lenient tag stripper.
QString visibleText(const QByteArray &xhtml);

/// Lenient extraction used for non-XML documents (regex based).
QString visibleTextLenient(const QByteArray &html);

/// Lowercases and strips diacritics (including Vietnamese đ/Đ) so that
/// "Tiếng Việt" folds to "tieng viet". @p map receives, for each folded
/// character, the index of the original character it came from.
QString fold(const QString &input, QList<int> *map = nullptr);

/// Plain text from a small HTML fragment (e.g. OPF description).
QString stripTags(const QString &html);

} // namespace yomu::text
