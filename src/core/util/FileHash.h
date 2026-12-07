#pragma once

#include <QByteArray>
#include <QString>

namespace yomu {

/// Lowercase hex MD5 of a file (matches Google Drive's md5Checksum).
/// Returns an empty string if the file cannot be read.
QString md5OfFile(const QString &path);
QString md5OfData(const QByteArray &data);

} // namespace yomu
