#pragma once

#include "auth/GoogleAuth.h"

namespace yomu {

class AppSettings;

/// Refresh token in the Secret Service (KWallet / GNOME Keyring) via QtKeychain.
/// Falls back to the settings store if the keychain is unavailable.
class KeychainTokenStore : public TokenStore
{
public:
    explicit KeychainTokenStore(AppSettings *settings);
    void load(std::function<void(const QString &)> done) override;
    void save(const QString &token) override;
    void clear() override;

private:
    SettingsTokenStore m_fallback;
};

} // namespace yomu
