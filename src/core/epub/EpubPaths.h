#pragma once

#include <QPair>
#include <QString>

namespace yomu::paths {

/// Directory part of a path inside the archive ("OEBPS/text/ch1.xhtml" -> "OEBPS/text/").
QString directoryOf(const QString &path);

/// Splits "a/b.xhtml#frag" into {"a/b.xhtml", "frag"}.
QPair<QString, QString> splitFragment(const QString &href);

/// Collapses "." and ".." segments and duplicate slashes. Never escapes above root.
QString normalize(const QString &path);

/// Resolves @p href (relative, percent-encoded, possibly with fragment) against
/// the document at @p basePath. The fragment is preserved.
/// resolve("OEBPS/text/ch1.xhtml", "../img/a%20b.png") -> "OEBPS/img/a b.png"
QString resolve(const QString &basePath, const QString &href);

/// True if href points outside the book (http:, mailto:, ...).
bool isExternal(const QString &href);

/// Best-effort MIME type from file extension.
QString mimeTypeForPath(const QString &path);

} // namespace yomu::paths
