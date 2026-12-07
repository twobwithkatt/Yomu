#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QUrl>

#include <memory>

namespace yomu {

class EpubBook;

/// Serves book resources and reader assets for the custom `yomu://` scheme:
///   yomu://book/<bookKey>/<archive path>   -> files inside the EPUB
///   yomu://book/_app/<asset>                -> reader.js, reader.css, qwebchannel.js
/// Everything lives on one origin so fonts/CSS/scripts load without CORS issues.
class ContentRegistry
{
public:
    static ContentRegistry &instance();

    static QString scheme() { return QStringLiteral("yomu"); }
    static QString host() { return QStringLiteral("book"); }
    static QString assetBase() { return QStringLiteral("yomu://book/_app/"); }
    static QUrl urlFor(const QString &bookKey, const QString &archivePath, const QString &fragment = {});
    /// Inverse of urlFor: {bookKey, archivePath, fragment}; empty key if not a book URL.
    struct Parsed {
        QString bookKey;
        QString path;
        QString fragment;
    };
    static Parsed parse(const QUrl &url);

    void registerBook(const QString &key, std::shared_ptr<const EpubBook> book);
    void unregisterBook(const QString &key);
    bool hasBook(const QString &key) const { return m_books.contains(key); }

    /// CSS injected into chapter documents served from now on.
    void setUserCss(const QString &css) { m_userCss = css; }
    QString userCss() const { return m_userCss; }
    /// Directory holding reader assets (default ":/web").
    void setAssetDir(const QString &dir) { m_assetDir = dir; }

    struct Response {
        int status = 404;
        QByteArray data;
        QByteArray mimeType;
    };
    Response fetch(const QUrl &url) const;

private:
    ContentRegistry() = default;
    Response fetchAsset(const QString &name) const;

    QHash<QString, std::shared_ptr<const EpubBook>> m_books;
    QString m_userCss;
    QString m_assetDir = QStringLiteral(":/web");
};

} // namespace yomu
