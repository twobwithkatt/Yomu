#include "KeychainTokenStore.h"

#include "app/AppSettings.h"

#include <qt6keychain/keychain.h>

namespace yomu {

namespace {
const QString Service = QStringLiteral("Yomu");
const QString Key = QStringLiteral("google-refresh-token");
} // namespace

KeychainTokenStore::KeychainTokenStore(AppSettings *settings)
    : m_fallback(settings)
{
}

void KeychainTokenStore::load(std::function<void(const QString &)> done)
{
    auto *job = new QKeychain::ReadPasswordJob(Service);
    job->setAutoDelete(true);
    job->setKey(Key);
    QObject::connect(job, &QKeychain::Job::finished, [this, job, done = std::move(done)](QKeychain::Job *) {
        if (job->error() == QKeychain::NoError && !job->textData().isEmpty()) {
            done(job->textData());
            return;
        }
        // Keychain unavailable or empty: try the fallback (older installs / no Secret Service).
        m_fallback.load(done);
    });
    job->start();
}

void KeychainTokenStore::save(const QString &token)
{
    auto *job = new QKeychain::WritePasswordJob(Service);
    job->setAutoDelete(true);
    job->setKey(Key);
    job->setTextData(token);
    QObject::connect(job, &QKeychain::Job::finished, [this, job, token](QKeychain::Job *) {
        if (job->error() == QKeychain::NoError)
            m_fallback.clear();
        else
            m_fallback.save(token);
    });
    job->start();
}

void KeychainTokenStore::clear()
{
    auto *job = new QKeychain::DeletePasswordJob(Service);
    job->setAutoDelete(true);
    job->setKey(Key);
    job->start();
    m_fallback.clear();
}

} // namespace yomu
