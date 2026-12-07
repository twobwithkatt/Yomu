#pragma once

#include <QByteArray>
#include <QString>

namespace yomu::xml {

/// Replaces HTML named entities (&nbsp;, &mdash; ...) that are undefined in XML
/// with numeric character references, so QXmlStreamReader and browsers in XML
/// mode can parse the document. Unknown entities are escaped as literal text.
QByteArray sanitizeEntities(const QByteArray &input);

/// True if @p data is well-formed XML.
bool isWellFormed(const QByteArray &data);

/// Inserts @p snippet right before </head>. If there is no head element,
/// a head is created right after the opening <html ...> tag; failing that the
/// snippet is prepended.
QByteArray injectIntoHead(const QByteArray &document, const QByteArray &snippet);

/// Escapes &, <, >, " for use in XML/HTML text or attributes.
QString escape(const QString &text);

} // namespace yomu::xml
