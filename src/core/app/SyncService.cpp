#include "SyncService.h"

#include "AppSettings.h"
#include "drive/DriveClient.h"
#include "library/Database.h"
#include "library/Types.h"
#include "sync/SyncDocument.h"

namespace yomu {

SyncService::SyncService(Database *db, AppSettings *settings, drive::DriveClient *drive, QObject *parent)
    : QObject(parent)
    , m_db(db)
    , m_settings(settings)
    , m_drive(drive)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(15000);
    connect(&m_debounce, &QTimer::timeout, this, &SyncService::syncNow);
    m_periodic.setInterval(5 * 60 * 1000);
    connect(&m_periodic, &QTimer::timeout, this, &SyncService::syncNow);
    m_lastSyncedAt = m_db->meta(QStringLiteral("sync:lastSyncedAt"), QStringLiteral("0")).toLongLong();
    m_remoteFileId = m_db->meta(QStringLiteral("sync:remoteFileId"));
}

void SyncService::setEnabled(bool e)
{
    if (m_enabled == e)
        return;
    m_enabled = e;
    if (e && m_settings->autoSync())
        m_periodic.start();
    else
        m_periodic.stop();
    Q_EMIT enabledChanged();
}

void SyncService::setPeriodicInterval(int ms)
{
    m_periodic.setInterval(ms);
}

void SyncService::scheduleSync()
{
    if (!m_enabled || !m_settings->autoSync())
        return;
    m_debounce.start();
}

void SyncService::syncNow()
{
    m_debounce.stop();
    if (!m_enabled || !m_drive)
        return;
    if (m_syncing) {
        m_pending = true; // run again once the current pass finishes
        return;
    }
    m_syncing = true;
    Q_EMIT syncingChanged();
    run(false);
}

void SyncService::run(bool retried)
{
    m_drive->readAppData(SyncDocument::fileName(), [this, retried](drive::Result<drive::DriveClient::AppDataFile> r) {
        if (!r.ok) {
            if (r.unauthorized() && !retried && m_refresher) {
                m_refresher([this](bool ok) {
                    if (ok)
                        run(true);
                    else
                        finish(false, tr("Your Google session has expired. Please sign in again."));
                });
                return;
            }
            finish(false, r.error);
            return;
        }

        SyncDocument remote;
        QString fileId;
        if (r.value.file) {
            fileId = r.value.file->id;
            QString parseError;
            const auto parsed = SyncDocument::fromJson(r.value.content, &parseError);
            if (!parsed) {
                // Never overwrite a document we don't understand (e.g. newer app version).
                finish(false, tr("Cloud reading data could not be read: %1").arg(parseError));
                return;
            }
            remote = *parsed;
        }

        SyncDocument merged = SyncDocument::merge(snapshotFromDatabase(*m_db), remote);
        merged.purgeTombstones(nowMs() - TombstoneLifetimeMs);
        m_db->purgeTombstones(nowMs() - TombstoneLifetimeMs);
        const int changes = applyToDatabase(merged, *m_db);

        if (r.value.file && merged == remote) {
            m_remoteFileId = fileId;
            Q_EMIT synced(changes, false);
            finish(true);
            return;
        }
        m_drive->writeAppData(SyncDocument::fileName(), fileId, merged.toJson(),
                              [this, changes](drive::Result<drive::DriveFile> w) {
                                  if (!w.ok) {
                                      finish(false, w.error);
                                      return;
                                  }
                                  m_remoteFileId = w.value.id;
                                  m_db->setMeta(QStringLiteral("sync:remoteFileId"), m_remoteFileId);
                                  Q_EMIT synced(changes, true);
                                  finish(true);
                              });
    });
}

void SyncService::finish(bool ok, const QString &error)
{
    if (ok) {
        m_lastSyncedAt = nowMs();
        m_db->setMeta(QStringLiteral("sync:lastSyncedAt"), QString::number(m_lastSyncedAt));
        Q_EMIT lastSyncedAtChanged();
    }
    if (m_lastError != error) {
        m_lastError = error;
        Q_EMIT lastErrorChanged();
    }
    m_syncing = false;
    Q_EMIT syncingChanged();
    if (m_pending) {
        m_pending = false;
        syncNow();
    }
}

} // namespace yomu
