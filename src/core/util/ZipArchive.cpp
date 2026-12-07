#include "ZipArchive.h"

#include <zlib.h>

#include <cstring>

namespace yomu {

namespace {

constexpr quint32 SigEndOfCentralDir = 0x06054b50;
constexpr quint32 SigCentralDirEntry = 0x02014b50;
constexpr quint32 SigLocalHeader = 0x04034b50;
constexpr qint64 EocdMinSize = 22;

quint16 le16(const uchar *p) { return quint16(p[0] | (p[1] << 8)); }
quint32 le32(const uchar *p)
{
    return quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16) | (quint32(p[3]) << 24);
}

std::optional<QByteArray> inflateRaw(const uchar *src, qint64 srcLen, qint64 expected)
{
    QByteArray out;
    out.resize(qMax<qint64>(expected, 0));

    z_stream zs;
    std::memset(&zs, 0, sizeof zs);
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
        return std::nullopt;

    zs.next_in = const_cast<Bytef *>(src);
    zs.avail_in = uInt(srcLen);
    zs.next_out = reinterpret_cast<Bytef *>(out.data());
    zs.avail_out = uInt(out.size());

    int ret = Z_OK;
    while (ret == Z_OK) {
        ret = inflate(&zs, Z_FINISH);
        if (ret == Z_BUF_ERROR || (ret == Z_OK && zs.avail_out == 0)) {
            // Declared size was wrong; grow the buffer (bounded).
            const qint64 produced = qint64(zs.total_out);
            const qint64 newSize = qMax<qint64>(out.size() * 2, 4096);
            if (newSize > ZipArchive::MaxEntrySize || zs.avail_in == 0) {
                inflateEnd(&zs);
                return std::nullopt;
            }
            out.resize(newSize);
            zs.next_out = reinterpret_cast<Bytef *>(out.data() + produced);
            zs.avail_out = uInt(newSize - produced);
            ret = Z_OK;
        }
    }
    const qint64 produced = qint64(zs.total_out);
    inflateEnd(&zs);
    if (ret != Z_STREAM_END)
        return std::nullopt;
    out.resize(produced);
    return out;
}

} // namespace

ZipArchive::ZipArchive() = default;
ZipArchive::~ZipArchive() { close(); }

void ZipArchive::close()
{
    if (m_file) {
        if (m_data && m_buffer.isEmpty())
            m_file->unmap(const_cast<uchar *>(m_data));
        m_file->close();
        m_file.reset();
    }
    m_buffer.clear();
    m_data = nullptr;
    m_size = 0;
    m_entries.clear();
    m_lowerToName.clear();
    m_order.clear();
}

bool ZipArchive::fail(const QString &message)
{
    m_error = message;
    close();
    return false;
}

bool ZipArchive::open(const QString &path)
{
    close();
    m_error.clear();
    m_file = std::make_unique<QFile>(path);
    if (!m_file->open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Cannot open %1: %2").arg(path, m_file->errorString()));
    m_size = m_file->size();
    if (m_size == 0)
        return fail(QStringLiteral("File is empty"));
    m_data = m_file->map(0, m_size);
    if (!m_data) {
        // Mapping can fail on exotic filesystems; fall back to reading.
        m_buffer = m_file->readAll();
        m_data = reinterpret_cast<const uchar *>(m_buffer.constData());
    }
    return parse();
}

bool ZipArchive::openData(const QByteArray &data)
{
    close();
    m_error.clear();
    if (data.isEmpty())
        return fail(QStringLiteral("Data is empty"));
    m_buffer = data;
    m_data = reinterpret_cast<const uchar *>(m_buffer.constData());
    m_size = m_buffer.size();
    return parse();
}

bool ZipArchive::parse()
{
    if (m_size < EocdMinSize)
        return fail(QStringLiteral("Not a ZIP archive (too small)"));

    // Locate End Of Central Directory, scanning back over a possible comment.
    const qint64 scanStart = qMax<qint64>(0, m_size - EocdMinSize - 0xFFFF);
    qint64 eocd = -1;
    for (qint64 pos = m_size - EocdMinSize; pos >= scanStart; --pos) {
        if (le32(m_data + pos) == SigEndOfCentralDir) {
            eocd = pos;
            break;
        }
    }
    if (eocd < 0)
        return fail(QStringLiteral("Not a ZIP archive (no central directory)"));

    const quint16 totalEntries = le16(m_data + eocd + 10);
    const quint32 cdSize = le32(m_data + eocd + 12);
    const quint32 cdOffset = le32(m_data + eocd + 16);
    if (cdOffset == 0xFFFFFFFFu || totalEntries == 0xFFFF)
        return fail(QStringLiteral("ZIP64 archives are not supported"));
    if (qint64(cdOffset) + qint64(cdSize) > eocd)
        return fail(QStringLiteral("Corrupt ZIP central directory"));

    qint64 pos = cdOffset;
    for (int i = 0; i < totalEntries; ++i) {
        if (pos + 46 > m_size || le32(m_data + pos) != SigCentralDirEntry)
            return fail(QStringLiteral("Corrupt ZIP central directory entry %1").arg(i));
        const uchar *p = m_data + pos;
        Entry e;
        e.flags = le16(p + 8);
        e.method = le16(p + 10);
        e.crc = le32(p + 16);
        e.compressedSize = le32(p + 20);
        e.uncompressedSize = le32(p + 24);
        const quint16 nameLen = le16(p + 28);
        const quint16 extraLen = le16(p + 30);
        const quint16 commentLen = le16(p + 32);
        e.localHeaderOffset = le32(p + 42);
        if (pos + 46 + nameLen > m_size)
            return fail(QStringLiteral("Corrupt ZIP entry name"));
        const QByteArray rawName(reinterpret_cast<const char *>(p + 46), nameLen);
        QString name = QString::fromUtf8(rawName);
        name.replace(QLatin1Char('\\'), QLatin1Char('/'));
        while (name.startsWith(QLatin1String("./")))
            name.remove(0, 2);
        pos += 46 + nameLen + extraLen + commentLen;

        if (name.isEmpty() || name.endsWith(QLatin1Char('/')))
            continue; // directory
        if (!m_entries.contains(name))
            m_order.append(name);
        m_entries.insert(name, e);
        m_lowerToName.insert(name.toLower(), name);
    }
    return true;
}

bool ZipArchive::contains(const QString &name) const
{
    return resolveName(name).has_value();
}

std::optional<QString> ZipArchive::resolveName(const QString &name) const
{
    if (m_entries.contains(name))
        return name;
    const auto it = m_lowerToName.constFind(name.toLower());
    if (it != m_lowerToName.constEnd())
        return it.value();
    return std::nullopt;
}

qint64 ZipArchive::uncompressedSize(const QString &name) const
{
    const auto resolved = resolveName(name);
    if (!resolved)
        return -1;
    return m_entries.value(*resolved).uncompressedSize;
}

std::optional<QByteArray> ZipArchive::read(const QString &name) const
{
    if (!m_data)
        return std::nullopt;
    const auto resolved = resolveName(name);
    if (!resolved)
        return std::nullopt;
    const Entry e = m_entries.value(*resolved);

    if (e.flags & 0x1)
        return std::nullopt; // encrypted
    if (e.uncompressedSize > MaxEntrySize)
        return std::nullopt;

    const qint64 lh = e.localHeaderOffset;
    if (lh + 30 > m_size || le32(m_data + lh) != SigLocalHeader)
        return std::nullopt;
    const quint16 nameLen = le16(m_data + lh + 26);
    const quint16 extraLen = le16(m_data + lh + 28);
    const qint64 dataStart = lh + 30 + nameLen + extraLen;
    if (dataStart + qint64(e.compressedSize) > m_size)
        return std::nullopt;
    const uchar *src = m_data + dataStart;

    std::optional<QByteArray> out;
    if (e.method == 0) {
        out = QByteArray(reinterpret_cast<const char *>(src), qsizetype(e.compressedSize));
    } else if (e.method == 8) {
        out = inflateRaw(src, e.compressedSize, e.uncompressedSize);
    } else {
        return std::nullopt;
    }
    if (!out)
        return std::nullopt;

    const uLong crc = crc32(crc32(0L, Z_NULL, 0), reinterpret_cast<const Bytef *>(out->constData()),
                            uInt(out->size()));
    if (quint32(crc) != e.crc)
        return std::nullopt;
    return out;
}

} // namespace yomu
