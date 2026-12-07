#include "LibraryModel.h"

#include "epub/TextExtractor.h"
#include "library/Database.h"

#include <QUrl>

namespace yomu {

LibraryModel::LibraryModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LibraryModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(m_items.size()); }

QHash<int, QByteArray> LibraryModel::roleNames() const
{
    return {{KeyRole, "key"},
            {TitleRole, "title"},
            {AuthorRole, "author"},
            {CoverUrlRole, "coverUrl"},
            {PercentRole, "percent"},
            {StatusRole, "status"},
            {DownloadedRole, "downloaded"},
            {DownloadingRole, "downloading"},
            {DownloadProgressRole, "downloadProgress"},
            {SourceRole, "source"},
            {LastOpenedRole, "lastOpened"},
            {AddedRole, "added"},
            {SizeRole, "size"},
            {DescriptionRole, "description"},
            {LanguageRole, "language"},
            {SearchTextRole, "searchText"}};
}

QString LibraryModel::statusFor(const BookRecord &book, double percent, bool hasProgress)
{
    if (book.finished)
        return QStringLiteral("finished");
    if (hasProgress && percent > 0.0)
        return QStringLiteral("reading");
    return QStringLiteral("unread");
}

LibraryModel::Item LibraryModel::makeItem(const Database &db, const BookRecord &book)
{
    Item item;
    item.book = book;
    if (const auto p = db.progress(book.key)) {
        item.percent = p->percent;
        item.hasProgress = true;
    }
    item.searchText = text::fold(book.title + QLatin1Char(' ') + book.author + QLatin1Char(' ') + book.driveFileName);
    return item;
}

QVariant LibraryModel::itemData(const Item &item, int role) const
{
    const BookRecord &b = item.book;
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole:
        return b.title;
    case KeyRole:
        return b.key;
    case AuthorRole:
        return b.author;
    case CoverUrlRole:
        return b.coverPath.isEmpty() ? QUrl() : QUrl::fromLocalFile(b.coverPath);
    case PercentRole:
        return item.percent;
    case StatusRole:
        return statusFor(b, item.percent, item.hasProgress);
    case DownloadedRole:
        return b.isDownloaded();
    case DownloadingRole:
        return item.downloading;
    case DownloadProgressRole:
        return item.downloadProgress;
    case SourceRole:
        return b.driveFileId.isEmpty() ? QStringLiteral("local") : QStringLiteral("drive");
    case LastOpenedRole:
        return b.lastOpenedAt;
    case AddedRole:
        return b.addedAt;
    case SizeRole:
        return b.size;
    case DescriptionRole:
        return b.description;
    case LanguageRole:
        return b.language;
    case SearchTextRole:
        return item.searchText;
    default:
        return {};
    }
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    return itemData(m_items.at(index.row()), role);
}

void LibraryModel::reload(const Database &db)
{
    beginResetModel();
    m_items.clear();
    for (const auto &book : db.books()) {
        Item item = makeItem(db, book);
        const auto dl = m_downloads.value(book.key, {false, 0.0});
        item.downloading = dl.first;
        item.downloadProgress = dl.second;
        m_items.append(item);
    }
    endResetModel();
    Q_EMIT countChanged();
}

int LibraryModel::indexOf(const QString &key) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).book.key == key)
            return i;
    }
    return -1;
}

void LibraryModel::refreshBook(const Database &db, const QString &key)
{
    const auto book = db.book(key);
    const int row = indexOf(key);
    if (!book) {
        if (row >= 0) {
            beginRemoveRows({}, row, row);
            m_items.removeAt(row);
            endRemoveRows();
            Q_EMIT countChanged();
        }
        return;
    }
    Item item = makeItem(db, *book);
    const auto dl = m_downloads.value(key, {false, 0.0});
    item.downloading = dl.first;
    item.downloadProgress = dl.second;
    if (row < 0) {
        beginInsertRows({}, int(m_items.size()), int(m_items.size()));
        m_items.append(item);
        endInsertRows();
        Q_EMIT countChanged();
    } else {
        m_items[row] = item;
        Q_EMIT dataChanged(index(row), index(row));
    }
}

void LibraryModel::setDownloadState(const QString &key, bool downloading, double progress)
{
    if (downloading)
        m_downloads.insert(key, {true, progress});
    else
        m_downloads.remove(key);
    const int row = indexOf(key);
    if (row < 0)
        return;
    m_items[row].downloading = downloading;
    m_items[row].downloadProgress = downloading ? progress : 0.0;
    Q_EMIT dataChanged(index(row), index(row), {DownloadingRole, DownloadProgressRole});
}

QVariantMap LibraryModel::get(int row) const
{
    QVariantMap out;
    if (row < 0 || row >= m_items.size())
        return out;
    const auto names = roleNames();
    for (auto it = names.cbegin(); it != names.cend(); ++it)
        out.insert(QString::fromLatin1(it.value()), itemData(m_items.at(row), it.key()));
    return out;
}

QVariantMap LibraryModel::getByKey(const QString &key) const { return get(indexOf(key)); }

// ---- Proxy -------------------------------------------------------------------

LibraryProxyModel::LibraryProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    sort(0);
    connect(this, &QAbstractItemModel::rowsInserted, this, &LibraryProxyModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &LibraryProxyModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &LibraryProxyModel::countChanged);
    connect(this, &QAbstractItemModel::layoutChanged, this, &LibraryProxyModel::countChanged);
}

void LibraryProxyModel::refilter()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    endFilterChange();
#else
    invalidateFilter();
#endif
    Q_EMIT countChanged();
}

void LibraryProxyModel::setSearch(const QString &s)
{
    if (s == m_search)
        return;
    m_search = s;
    m_foldedSearch = text::fold(s.simplified());
    refilter();
    Q_EMIT searchChanged();
}

void LibraryProxyModel::setFilter(const QString &f)
{
    if (f == m_filter)
        return;
    m_filter = f;
    refilter();
    Q_EMIT filterChanged();
}

void LibraryProxyModel::setSortMode(const QString &m)
{
    if (m == m_sortMode)
        return;
    m_sortMode = m;
    invalidate();
    sort(0);
    Q_EMIT sortModeChanged();
    Q_EMIT countChanged();
}

bool LibraryProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    if (!m_foldedSearch.isEmpty()) {
        const QString hay = idx.data(LibraryModel::SearchTextRole).toString();
        const QStringList words = m_foldedSearch.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const QString &w : words) {
            if (!hay.contains(w))
                return false;
        }
    }
    if (m_filter == QLatin1String("all") || m_filter.isEmpty())
        return true;
    if (m_filter == QLatin1String("downloaded"))
        return idx.data(LibraryModel::DownloadedRole).toBool();
    if (m_filter == QLatin1String("drive") || m_filter == QLatin1String("local"))
        return idx.data(LibraryModel::SourceRole).toString() == m_filter;
    return idx.data(LibraryModel::StatusRole).toString() == m_filter;
}

bool LibraryProxyModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    auto str = [](const QModelIndex &i, int role) { return i.data(role).toString(); };
    auto num = [](const QModelIndex &i, int role) { return i.data(role).toDouble(); };
    const int byTitle = QString::localeAwareCompare(str(left, LibraryModel::TitleRole), str(right, LibraryModel::TitleRole));
    if (m_sortMode == QLatin1String("title"))
        return byTitle < 0;
    if (m_sortMode == QLatin1String("author")) {
        const int c = QString::localeAwareCompare(str(left, LibraryModel::AuthorRole), str(right, LibraryModel::AuthorRole));
        return c != 0 ? c < 0 : byTitle < 0;
    }
    int role = LibraryModel::LastOpenedRole;
    if (m_sortMode == QLatin1String("added"))
        role = LibraryModel::AddedRole;
    else if (m_sortMode == QLatin1String("progress"))
        role = LibraryModel::PercentRole;
    const double a = num(left, role);
    const double b = num(right, role);
    if (a != b)
        return a > b; // newest / most progress first
    if (role == LibraryModel::LastOpenedRole) {
        const double addedA = num(left, LibraryModel::AddedRole);
        const double addedB = num(right, LibraryModel::AddedRole);
        if (addedA != addedB)
            return addedA > addedB;
    }
    return byTitle < 0;
}

QVariantMap LibraryProxyModel::get(int row) const
{
    auto *src = qobject_cast<LibraryModel *>(sourceModel());
    if (!src || row < 0 || row >= rowCount())
        return {};
    return src->get(mapToSource(index(row, 0)).row());
}

} // namespace yomu
