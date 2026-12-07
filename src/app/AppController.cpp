#include "AppController.h"

#include "LanguageManager.h"
#include "drive/DriveClient.h"
#include "library/Database.h"

#ifdef YOMU_HAVE_KEYCHAIN
#include "KeychainTokenStore.h"
#endif

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QTimer>

namespace yomu {

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<AppSettings>())
    , m_db(std::make_unique<Database>())
    , m_nam(new QNetworkAccessManager(this))
{
    m_settings->setBuiltInGoogleClient(QStringLiteral(YOMU_GOOGLE_CLIENT_ID), QStringLiteral(YOMU_GOOGLE_CLIENT_SECRET));
    m_language = new LanguageManager(m_settings.get(), this);
    connect(m_language, &LanguageManager::languageApplied, this, &AppController::languageChanged);
}

AppController::~AppController()
{
    // Services reference the database; destroy them first.
    m_auth.reset();
    m_sync.reset();
    m_library.reset();
    m_drive.reset();
    m_db.reset();
}

bool AppController::initialize(QQmlEngine *engine, const QString &dataDir)
{
    m_dataDir = dataDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : dataDir;
    QDir().mkpath(m_dataDir);
    if (!m_db->open(m_dataDir + QStringLiteral("/library.sqlite"))) {
        qWarning("Cannot open library database: %s", qPrintable(m_db->lastError()));
        return false;
    }

    m_drive = std::make_unique<drive::DriveClient>(m_nam);
    m_library = std::make_unique<LibraryService>(m_db.get(), m_settings.get(), m_drive.get(), m_dataDir);
    m_sync = std::make_unique<SyncService>(m_db.get(), m_settings.get(), m_drive.get());
#ifdef YOMU_HAVE_KEYCHAIN
    std::unique_ptr<TokenStore> store = std::make_unique<KeychainTokenStore>(m_settings.get());
#else
    std::unique_ptr<TokenStore> store = std::make_unique<SettingsTokenStore>(m_settings.get());
#endif
    m_auth = std::make_unique<GoogleAuth>(m_settings.get(), m_drive.get(), m_nam, std::move(store));

    // ---- Wiring --------------------------------------------------------------
    connect(m_auth.get(), &GoogleAuth::openUrlRequested, this, [](const QUrl &url) { QDesktopServices::openUrl(url); });
    m_sync->setTokenRefresher([this](std::function<void(bool)> done) { m_auth->refresh(std::move(done)); });
    connect(m_auth.get(), &GoogleAuth::signedInChanged, this, [this] {
        m_sync->setEnabled(m_auth->signedIn());
        if (m_auth->signedIn()) {
            m_library->refreshDrive();
            m_sync->syncNow();
        }
    });
    connect(m_drive.get(), &drive::DriveClient::unauthorized, this, [this] { m_auth->refresh([](bool) {}); });
    connect(m_settings.get(), &AppSettings::driveFolderChanged, this, [this] {
        if (m_auth->signedIn())
            m_library->refreshDrive();
    });
    connect(m_settings.get(), &AppSettings::autoSyncChanged, this, [this] {
        m_sync->setEnabled(false);
        m_sync->setEnabled(m_auth->signedIn());
    });
    connect(m_sync.get(), &SyncService::synced, this, [this](int changes, bool) {
        if (changes > 0)
            m_library->reload();
    });
    connect(m_sync.get(), &SyncService::lastErrorChanged, this, [this] {
        if (!m_sync->lastError().isEmpty())
            Q_EMIT notify(m_sync->lastError(), true);
    });
    connect(m_library.get(), &LibraryService::errorOccurred, this, [this](const QString &msg) { Q_EMIT notify(msg, true); });
    connect(m_library.get(), &LibraryService::driveRefreshed, this, [this](int added, int) {
        if (added > 0)
            Q_EMIT notify(tr("%n new book(s) from Google Drive", nullptr, added), false);
    });
    connect(m_auth.get(), &GoogleAuth::lastErrorChanged, this, [this] {
        if (!m_auth->lastError().isEmpty())
            Q_EMIT notify(m_auth->lastError(), true);
    });

    m_language->setEngine(engine);
    m_language->apply();
    m_auth->restore();
    return true;
}

void AppController::shutdown(int timeoutMs)
{
    if (!m_sync || !m_sync->enabled())
        return;
    m_sync->syncNow();
    QElapsedTimer timer;
    timer.start();
    QEventLoop loop;
    while (m_sync->syncing() && timer.elapsed() < timeoutMs) {
        QTimer::singleShot(50, &loop, &QEventLoop::quit);
        loop.exec();
    }
}

QVariantMap AppController::debug() const
{
    return {{QStringLiteral("section"), qEnvironmentVariable("YOMU_DEBUG_SECTION")},
            {QStringLiteral("openIndex"), qEnvironmentVariableIsSet("YOMU_DEBUG_OPEN") ? qEnvironmentVariableIntValue("YOMU_DEBUG_OPEN") : -1},
            {QStringLiteral("panel"), qEnvironmentVariable("YOMU_DEBUG_PANEL")}};
}

QString AppController::language() const { return m_language->effectiveLanguage(); }

QStringList AppController::fontFamilies() const
{
    QStringList out;
    for (const QString &family : QFontDatabase::families()) {
        if (family.startsWith(QLatin1Char('.')) || QFontDatabase::isPrivateFamily(family))
            continue;
        // Skip symbol / emoji / icon fonts; they can't render prose.
        const auto systems = QFontDatabase::writingSystems(family);
        if (!systems.contains(QFontDatabase::Latin))
            continue;
        if (family.contains(QLatin1String("Emoji"), Qt::CaseInsensitive) || family.contains(QLatin1String("Symbol"), Qt::CaseInsensitive)
            || family.contains(QLatin1String("Icons"), Qt::CaseInsensitive))
            continue;
        out.append(family);
    }
    out.removeDuplicates();
    out.sort(Qt::CaseInsensitive);
    return out;
}

QString AppController::version() const { return QCoreApplication::applicationVersion(); }

bool AppController::isKde() const
{
    return qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QLatin1String("KDE"), Qt::CaseInsensitive);
}

bool AppController::isFlatpak() const { return QFile::exists(QStringLiteral("/.flatpak-info")); }

void AppController::listDriveFolders(const QString &filter)
{
    m_foldersLoading = true;
    Q_EMIT driveFoldersChanged();
    m_drive->listFolders(filter, [this](drive::Result<QList<drive::DriveFile>> r) {
        m_foldersLoading = false;
        m_driveFolders.clear();
        if (r.ok) {
            for (const auto &f : r.value) {
                m_driveFolders.append(QVariantMap{{QStringLiteral("id"), f.id},
                                                  {QStringLiteral("name"), f.name},
                                                  {QStringLiteral("owner"), f.ownerName},
                                                  {QStringLiteral("shared"), f.shared}});
            }
        } else {
            Q_EMIT notify(tr("Could not list Google Drive folders: %1").arg(r.error), true);
        }
        Q_EMIT driveFoldersChanged();
    });
}

void AppController::chooseDriveFolder(const QString &id, const QString &name)
{
    m_settings->setDriveFolderName(name);
    m_settings->setDriveFolderId(id);
}

void AppController::useDriveFolderLink(const QString &linkOrId)
{
    const auto id = drive::extractFolderId(linkOrId);
    if (!id) {
        Q_EMIT folderLinkResolved(false, tr("That doesn't look like a Google Drive folder link."));
        return;
    }
    m_drive->fileMetadata(*id, [this](drive::Result<drive::DriveFile> r) {
        if (!r.ok) {
            Q_EMIT folderLinkResolved(false, tr("Could not open the folder: %1").arg(r.error));
            return;
        }
        if (!r.value.isFolder()) {
            Q_EMIT folderLinkResolved(false, tr("The link points to a file, not a folder."));
            return;
        }
        chooseDriveFolder(r.value.id, r.value.name);
        Q_EMIT folderLinkResolved(true, r.value.name);
    });
}

void AppController::disconnectDriveFolder()
{
    m_settings->setDriveFolderId(QString());
    m_settings->setDriveFolderName(QString());
    m_library->applyDriveListing({}); // keep downloaded books as local ones
}

void AppController::openExternal(const QUrl &url)
{
    if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")
        || url.scheme() == QLatin1String("mailto"))
        QDesktopServices::openUrl(url);
}

void AppController::copyText(const QString &text) { QGuiApplication::clipboard()->setText(text); }

QString AppController::formatSize(qint64 bytes) const { return QLocale().formattedDataSize(bytes); }

QString AppController::formatRelativeTime(qint64 ms) const
{
    if (ms <= 0)
        return tr("never");
    const qint64 secs = (QDateTime::currentMSecsSinceEpoch() - ms) / 1000;
    if (secs < 60)
        return tr("just now");
    if (secs < 3600)
        return tr("%n minute(s) ago", nullptr, int(secs / 60));
    if (secs < 86400)
        return tr("%n hour(s) ago", nullptr, int(secs / 3600));
    return QLocale().toString(QDateTime::fromMSecsSinceEpoch(ms).date(), QLocale::ShortFormat);
}

void AppController::clearDownloads()
{
    for (const auto &book : m_db->books()) {
        if (!book.driveFileId.isEmpty() && book.isDownloaded())
            m_library->removeDownload(book.key);
    }
}

} // namespace yomu
