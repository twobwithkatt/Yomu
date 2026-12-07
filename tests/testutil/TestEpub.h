#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace yomu::test {

/// Writes ZIP archives (stored or deflated) for tests.
class ZipWriter
{
public:
    void add(const QString &name, const QByteArray &data, bool deflate = true);
    QByteArray finish(const QByteArray &comment = {}) const;
    bool writeTo(const QString &path) const;

private:
    struct Item {
        QString name;
        QByteArray data;
        bool deflate;
    };
    QList<Item> m_items;
};

/// Builder for small, valid EPUB files with sensible defaults.
class EpubBuilder
{
public:
    enum class TocKind { Nav, Ncx, Both, None };

    EpubBuilder &title(const QString &t) { m_title = t; return *this; }
    EpubBuilder &author(const QString &a) { m_authors.append(a); return *this; }
    EpubBuilder &language(const QString &l) { m_language = l; return *this; }
    EpubBuilder &opfDir(const QString &d) { m_opfDir = d; return *this; }
    EpubBuilder &toc(TocKind k) { m_toc = k; return *this; }
    /// Adds a chapter with a body (inner XHTML). Returns its spine index.
    int chapter(const QString &title, const QString &bodyXhtml, const QString &fileName = {});
    /// Adds a cover image declared via EPUB3 properties (or EPUB2 meta when epub2Meta).
    EpubBuilder &cover(const QByteArray &png, bool epub2Meta = false);
    EpubBuilder &extraFile(const QString &path, const QByteArray &data, const QString &mediaType = {});

    QByteArray build() const;
    bool writeTo(const QString &path) const;

    static QByteArray tinyPng();

private:
    QString m_title = QStringLiteral("Test Book");
    QStringList m_authors;
    QString m_language = QStringLiteral("en");
    QString m_opfDir = QStringLiteral("OEBPS");
    TocKind m_toc = TocKind::Nav;
    struct Chapter {
        QString title;
        QString file;
        QString body;
    };
    QList<Chapter> m_chapters;
    QByteArray m_cover;
    bool m_coverEpub2 = false;
    struct Extra {
        QString path;
        QByteArray data;
        QString mediaType;
    };
    QList<Extra> m_extras;
};

/// Wraps body markup into a complete XHTML document.
QByteArray xhtmlDocument(const QString &title, const QString &body);

} // namespace yomu::test
