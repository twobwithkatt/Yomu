#pragma once

#include "app/AppSettings.h"
#include "app/LibraryService.h"
#include "app/SyncService.h"
#include "auth/GoogleAuth.h"

#include <QObject>
#include <QStringList>
#include <QVariantList>

#include <memory>

class QNetworkAccessManager;
class QQmlEngine;

namespace yomu {

class Database;
class LanguageManager;
namespace drive {
class DriveClient;
}

/// Root object exposed to QML as the `App` singleton. Owns and wires every service.
class AppController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(yomu::AppSettings *settings READ settings CONSTANT)
    Q_PROPERTY(yomu::LibraryService *library READ library CONSTANT)
    Q_PROPERTY(yomu::SyncService *sync READ sync CONSTANT)
    Q_PROPERTY(yomu::GoogleAuth *auth READ auth CONSTANT)
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)
    Q_PROPERTY(QStringList fontFamilies READ fontFamilies CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool isKde READ isKde CONSTANT)
    Q_PROPERTY(bool isFlatpak READ isFlatpak CONSTANT)
    Q_PROPERTY(QVariantList driveFolders READ driveFolders NOTIFY driveFoldersChanged)
    Q_PROPERTY(bool driveFoldersLoading READ driveFoldersLoading NOTIFY driveFoldersChanged)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    /// Developer/screenshot helpers from YOMU_DEBUG_* environment variables.
    Q_PROPERTY(QVariantMap debug READ debug CONSTANT)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    /// Opens the database, restores the Google session, applies the language.
    bool initialize(QQmlEngine *engine, const QString &dataDir = {});
    /// Best-effort final sync before quitting (blocks up to @p timeoutMs).
    void shutdown(int timeoutMs = 4000);

    AppSettings *settings() const { return m_settings.get(); }
    LibraryService *library() const { return m_library.get(); }
    SyncService *sync() const { return m_sync.get(); }
    GoogleAuth *auth() const { return m_auth.get(); }
    QString language() const;
    QStringList fontFamilies() const;
    QString version() const;
    bool isKde() const;
    bool isFlatpak() const;
    QVariantList driveFolders() const { return m_driveFolders; }
    bool driveFoldersLoading() const { return m_foldersLoading; }
    QString dataDir() const { return m_dataDir; }
    QVariantMap debug() const;

    Q_INVOKABLE void listDriveFolders(const QString &filter = {});
    Q_INVOKABLE void chooseDriveFolder(const QString &id, const QString &name);
    /// Accepts a share link or id; resolves the folder name. Emits folderLinkResolved.
    Q_INVOKABLE void useDriveFolderLink(const QString &linkOrId);
    Q_INVOKABLE void disconnectDriveFolder();
    Q_INVOKABLE void openExternal(const QUrl &url);
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE QString formatSize(qint64 bytes) const;
    Q_INVOKABLE QString formatRelativeTime(qint64 msSinceEpoch) const;
    Q_INVOKABLE void clearDownloads();

Q_SIGNALS:
    void languageChanged();
    void driveFoldersChanged();
    void folderLinkResolved(bool ok, const QString &message);
    /// Transient message for a toast.
    void notify(const QString &message, bool isError);

private:
    std::unique_ptr<AppSettings> m_settings;
    std::unique_ptr<Database> m_db;
    QNetworkAccessManager *m_nam = nullptr;
    std::unique_ptr<drive::DriveClient> m_drive;
    std::unique_ptr<LibraryService> m_library;
    std::unique_ptr<SyncService> m_sync;
    std::unique_ptr<GoogleAuth> m_auth;
    LanguageManager *m_language = nullptr;
    QVariantList m_driveFolders;
    bool m_foldersLoading = false;
    QString m_dataDir;
};

} // namespace yomu
