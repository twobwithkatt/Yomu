#pragma once

#include <QByteArray>
#include <QFile>
#include <QHash>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>

namespace yomu {

/// Minimal read-only ZIP reader (stored + deflate), enough for EPUB containers.
/// The archive is memory-mapped when opened from a file.
class ZipArchive
{
public:
    ZipArchive();
    ~ZipArchive();
    ZipArchive(const ZipArchive &) = delete;
    ZipArchive &operator=(const ZipArchive &) = delete;

    bool open(const QString &path);
    bool openData(const QByteArray &data);
    void close();

    bool isOpen() const { return m_data != nullptr; }
    QString errorString() const { return m_error; }

    /// Entry names in central-directory order (directories excluded).
    QStringList entries() const { return m_order; }
    bool contains(const QString &name) const;
    /// Returns the exact entry name for @p name, falling back to a
    /// case-insensitive match (many EPUBs reference files with wrong case).
    std::optional<QString> resolveName(const QString &name) const;
    std::optional<QByteArray> read(const QString &name) const;
    qint64 uncompressedSize(const QString &name) const;

    /// Hard limit for a single decompressed entry (protects against zip bombs).
    static constexpr qint64 MaxEntrySize = 512ll * 1024 * 1024;

private:
    struct Entry {
        quint16 method = 0;
        quint16 flags = 0;
        quint32 crc = 0;
        quint32 compressedSize = 0;
        quint32 uncompressedSize = 0;
        quint32 localHeaderOffset = 0;
    };

    bool parse();
    bool fail(const QString &message);

    std::unique_ptr<QFile> m_file;
    QByteArray m_buffer;
    const uchar *m_data = nullptr;
    qint64 m_size = 0;
    QHash<QString, Entry> m_entries;
    QHash<QString, QString> m_lowerToName;
    QStringList m_order;
    QString m_error;
};

} // namespace yomu
