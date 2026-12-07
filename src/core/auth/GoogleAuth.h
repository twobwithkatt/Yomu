#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <memory>

class QNetworkAccessManager;
class QTcpServer;
class QTcpSocket;

namespace yomu {

class AppSettings;
namespace drive {
class DriveClient;
}

/// Where the long-lived refresh token is kept (system keychain in the app,
/// QSettings fallback, memory in tests). All calls may complete asynchronously.
class TokenStore
{
public:
    virtual ~TokenStore() = default;
    virtual void load(std::function<void(const QString &token)> done) = 0;
    virtual void save(const QString &token) = 0;
    virtual void clear() = 0;
};

/// Fallback store inside the application settings file.
class SettingsTokenStore : public TokenStore
{
public:
    explicit SettingsTokenStore(AppSettings *settings);
    void load(std::function<void(const QString &)> done) override;
    void save(const QString &token) override;
    void clear() override;

private:
    AppSettings *m_settings;
};

namespace oauth {
/// RFC 7636 helpers.
QString generateVerifier();
QString challengeFor(const QString &verifier);
QString randomState();
/// Parses "GET /path?x=y HTTP/1.1" -> query items of the request target.
QUrl requestTarget(const QByteArray &requestHead);
} // namespace oauth

/// Google OAuth 2.0 for installed apps: loopback redirect + PKCE.
/// Scopes: drive.readonly (read the user's book folder) + drive.appdata
/// (private sync document).
class GoogleAuth : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY signedInChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool waitingForBrowser READ waitingForBrowser NOTIFY busyChanged)
    Q_PROPERTY(QString accountName READ accountName NOTIFY accountChanged)
    Q_PROPERTY(QString accountEmail READ accountEmail NOTIFY accountChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QUrl authorizationUrl READ authorizationUrl NOTIFY busyChanged)

public:
    GoogleAuth(AppSettings *settings, drive::DriveClient *drive, QNetworkAccessManager *nam,
               std::unique_ptr<TokenStore> store, QObject *parent = nullptr);
    ~GoogleAuth() override;

    bool signedIn() const { return m_signedIn; }
    bool busy() const { return m_busy; }
    bool waitingForBrowser() const;
    QString accountName() const { return m_accountName; }
    QString accountEmail() const { return m_accountEmail; }
    QString lastError() const { return m_lastError; }
    QUrl authorizationUrl() const { return m_authUrl; }
    QString accessToken() const { return m_accessToken; }
    quint16 redirectPort() const;

    /// Restores a previous session from the token store (silent).
    Q_INVOKABLE void restore();
    /// Starts the browser sign-in flow; emits openUrlRequested.
    Q_INVOKABLE void signIn();
    Q_INVOKABLE void cancelSignIn();
    Q_INVOKABLE void signOut();
    /// Obtains a fresh access token using the refresh token.
    void refresh(std::function<void(bool ok)> done);

    // Endpoints (overridable for tests).
    QUrl authEndpoint = QUrl(QStringLiteral("https://accounts.google.com/o/oauth2/v2/auth"));
    QUrl tokenEndpoint = QUrl(QStringLiteral("https://oauth2.googleapis.com/token"));
    QUrl revokeEndpoint = QUrl(QStringLiteral("https://oauth2.googleapis.com/revoke"));
    int signInTimeoutMs = 5 * 60 * 1000;

Q_SIGNALS:
    void signedInChanged();
    void busyChanged();
    void accountChanged();
    void lastErrorChanged();
    void openUrlRequested(const QUrl &url);
    /// A new access token is available (after sign-in or refresh).
    void accessTokenChanged();

private:
    void setBusy(bool b);
    void setError(const QString &e);
    void setSignedIn(bool s);
    void onConnection();
    void handleCallback(QTcpSocket *socket, const QByteArray &head);
    void exchangeCode(const QString &code);
    void handleTokenResponse(const QByteArray &body, int status, bool isRefresh, std::function<void(bool)> done);
    void fetchAccount();
    void stopServer();
    void resetSession();

    AppSettings *m_settings;
    QPointer<drive::DriveClient> m_drive;
    QPointer<QNetworkAccessManager> m_nam;
    std::unique_ptr<TokenStore> m_store;
    QTcpServer *m_server = nullptr;
    QTimer m_refreshTimer;
    QTimer m_timeout;
    QString m_verifier;
    QString m_state;
    QString m_redirectUri;
    QUrl m_authUrl;
    QString m_accessToken;
    QString m_refreshToken;
    QString m_accountName;
    QString m_accountEmail;
    QString m_lastError;
    bool m_signedIn = false;
    bool m_busy = false;
    QList<std::function<void(bool)>> m_refreshWaiters;
};

} // namespace yomu
