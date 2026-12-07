#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

namespace yomu {

class AppSettings;
class Database;
namespace drive {
class DriveClient;
}

/// Pulls the sync document from Drive's appDataFolder, merges it with the
/// local database and pushes the result back when it changed.
class SyncService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool syncing READ syncing NOTIFY syncingChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(qint64 lastSyncedAt READ lastSyncedAt NOTIFY lastSyncedAtChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    SyncService(Database *db, AppSettings *settings, drive::DriveClient *drive, QObject *parent = nullptr);

    bool syncing() const { return m_syncing; }
    bool enabled() const { return m_enabled; }
    /// Enabled while signed in to Google.
    void setEnabled(bool e);
    qint64 lastSyncedAt() const { return m_lastSyncedAt; }
    QString lastError() const { return m_lastError; }

    /// Called on 401 to obtain a fresh token; must call back with success.
    void setTokenRefresher(std::function<void(std::function<void(bool)>)> refresher) { m_refresher = std::move(refresher); }

    /// Debounce interval for scheduleSync() (ms).
    void setDebounceInterval(int ms) { m_debounce.setInterval(ms); }
    void setPeriodicInterval(int ms);

    Q_INVOKABLE void syncNow();
    /// Requests a sync soon (coalesces bursts of local changes).
    Q_INVOKABLE void scheduleSync();

    /// Tombstones older than this are dropped from the shared document.
    static constexpr qint64 TombstoneLifetimeMs = 180ll * 24 * 3600 * 1000;

Q_SIGNALS:
    void syncingChanged();
    void enabledChanged();
    void lastSyncedAtChanged();
    void lastErrorChanged();
    /// Emitted after a successful sync. @p localChanges rows were updated from the cloud.
    void synced(int localChanges, bool uploaded);

private:
    void run(bool retried);
    void finish(bool ok, const QString &error = {});

    Database *m_db;
    AppSettings *m_settings;
    QPointer<drive::DriveClient> m_drive;
    std::function<void(std::function<void(bool)>)> m_refresher;
    QTimer m_debounce;
    QTimer m_periodic;
    bool m_enabled = false;
    bool m_syncing = false;
    bool m_pending = false;
    qint64 m_lastSyncedAt = 0;
    QString m_lastError;
    QString m_remoteFileId;
};

} // namespace yomu
