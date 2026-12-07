#pragma once

#include "library/Types.h"

#include <QAbstractListModel>
#include <QHash>
#include <QSortFilterProxyModel>

namespace yomu {

class Database;

/// All books in the library with their reading state.
class LibraryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Role {
        KeyRole = Qt::UserRole + 1,
        TitleRole,
        AuthorRole,
        CoverUrlRole,
        PercentRole,
        StatusRole,          ///< "unread" | "reading" | "finished"
        DownloadedRole,
        DownloadingRole,
        DownloadProgressRole,
        SourceRole,          ///< "drive" | "local"
        LastOpenedRole,
        AddedRole,
        SizeRole,
        DescriptionRole,
        LanguageRole,
        SearchTextRole,      ///< folded title + author for diacritic-free search
    };
    Q_ENUM(Role)

    explicit LibraryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return int(m_items.size()); }

    /// Reloads everything from the database (keeps transient download state).
    void reload(const Database &db);
    /// Refreshes a single book (after download, progress change...).
    void refreshBook(const Database &db, const QString &key);
    void setDownloadState(const QString &key, bool downloading, double progress);

    int indexOf(const QString &key) const;
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE QVariantMap getByKey(const QString &key) const;

    static QString statusFor(const BookRecord &book, double percent, bool hasProgress);

Q_SIGNALS:
    void countChanged();

private:
    struct Item {
        BookRecord book;
        double percent = 0.0;
        bool hasProgress = false;
        bool downloading = false;
        double downloadProgress = 0.0;
        QString searchText;
    };
    static Item makeItem(const Database &db, const BookRecord &book);
    QVariant itemData(const Item &item, int role) const;

    QList<Item> m_items;
    QHash<QString, QPair<bool, double>> m_downloads;
};

/// Filtering / sorting view for QML.
class LibraryProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    explicit LibraryProxyModel(QObject *parent = nullptr);

    QString search() const { return m_search; }
    void setSearch(const QString &s);
    /// "all" | "reading" | "unread" | "finished" | "downloaded" | "drive" | "local"
    QString filter() const { return m_filter; }
    void setFilter(const QString &f);
    /// "recent" | "title" | "author" | "added" | "progress"
    QString sortMode() const { return m_sortMode; }
    void setSortMode(const QString &m);
    int count() const { return rowCount(); }

    Q_INVOKABLE QVariantMap get(int row) const;

Q_SIGNALS:
    void searchChanged();
    void filterChanged();
    void sortModeChanged();
    void countChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    void refilter();
    QString m_search;
    QString m_foldedSearch;
    QString m_filter = QStringLiteral("all");
    QString m_sortMode = QStringLiteral("recent");
};

} // namespace yomu
