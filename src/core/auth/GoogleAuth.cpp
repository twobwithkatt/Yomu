#include "GoogleAuth.h"

#include "app/AppSettings.h"
#include "drive/DriveApi.h"
#include "drive/DriveClient.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>

namespace yomu {

// ---- Token stores ------------------------------------------------------------------

SettingsTokenStore::SettingsTokenStore(AppSettings *settings)
    : m_settings(settings)
{
}

void SettingsTokenStore::load(std::function<void(const QString &)> done)
{
    done(QString::fromUtf8(QByteArray::fromBase64(m_settings->value(QStringLiteral("auth/token")).toByteArray())));
}

void SettingsTokenStore::save(const QString &token)
{
    // Obfuscation only; the real protection is the system keychain when available.
    m_settings->setValue(QStringLiteral("auth/token"), token.toUtf8().toBase64());
    m_settings->sync();
}

void SettingsTokenStore::clear()
{
    m_settings->remove(QStringLiteral("auth/token"));
    m_settings->sync();
}

// ---- PKCE helpers --------------------------------------------------------------------

namespace oauth {

namespace {
QString randomUrlSafe(int bytes)
{
    QByteArray raw(bytes, Qt::Uninitialized);
    for (int i = 0; i < bytes; ++i)
        raw[i] = char(QRandomGenerator::system()->bounded(256));
    return QString::fromLatin1(raw.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}
} // namespace

QString generateVerifier() { return randomUrlSafe(48); } // 64 chars
QString randomState() { return randomUrlSafe(16); }

QString challengeFor(const QString &verifier)
{
    const QByteArray digest = QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QUrl requestTarget(const QByteArray &requestHead)
{
    const int lineEnd = requestHead.indexOf("\r\n");
    const QByteArray line = lineEnd >= 0 ? requestHead.left(lineEnd) : requestHead;
    const QList<QByteArray> parts = line.split(' ');
    if (parts.size() < 3 || parts.at(0) != "GET")
        return {};
    return QUrl(QStringLiteral("http://127.0.0.1") + QString::fromLatin1(parts.at(1)));
}

} // namespace oauth

// ---- GoogleAuth --------------------------------------------------------------------------

namespace {

QByteArray callbackPage(bool ok)
{
    const QString title = QStringLiteral("Yomu");
    const QString heading = ok ? QStringLiteral("✓ Signed in / Đã đăng nhập") : QStringLiteral("Sign-in failed / Đăng nhập thất bại");
    const QString text = ok ? QStringLiteral("You can close this tab and return to Yomu.<br>Bạn có thể đóng tab này và quay lại Yomu.")
                            : QStringLiteral("Please return to Yomu and try again.<br>Hãy quay lại Yomu và thử lại.");
    const QByteArray html = QStringLiteral(
        "<!doctype html><html><head><meta charset=\"utf-8\"><title>%1</title><style>"
        "body{font-family:system-ui,sans-serif;display:flex;align-items:center;justify-content:center;height:100vh;margin:0;"
        "background:#f5f5f7;color:#1d1d1f}@media(prefers-color-scheme:dark){body{background:#1c1c1e;color:#f5f5f7}}"
        "div{text-align:center}h1{font-weight:600}p{opacity:.7;line-height:1.6}</style></head>"
        "<body><div><h1>%2</h1><p>%3</p></div></body></html>")
                                .arg(title, heading, text)
                                .toUtf8();
    return "HTTP/1.1 " + QByteArray(ok ? "200 OK" : "400 Bad Request")
        + "\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: "
        + QByteArray::number(html.size()) + "\r\n\r\n" + html;
}

QByteArray formBody(const QList<QPair<QString, QString>> &items)
{
    QByteArray out;
    for (const auto &[k, v] : items) {
        if (!out.isEmpty())
            out += '&';
        out += QUrl::toPercentEncoding(k) + '=' + QUrl::toPercentEncoding(v);
    }
    return out;
}

} // namespace

GoogleAuth::GoogleAuth(AppSettings *settings, drive::DriveClient *drive, QNetworkAccessManager *nam,
                       std::unique_ptr<TokenStore> store, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_drive(drive)
    , m_nam(nam)
    , m_store(std::move(store))
{
    m_refreshTimer.setSingleShot(true);
    connect(&m_refreshTimer, &QTimer::timeout, this, [this] { refresh([](bool) {}); });
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        setError(tr("Sign-in timed out. Please try again."));
        cancelSignIn();
    });
    m_accountName = m_settings->value(QStringLiteral("auth/accountName")).toString();
    m_accountEmail = m_settings->value(QStringLiteral("auth/accountEmail")).toString();
}

GoogleAuth::~GoogleAuth() { stopServer(); }

bool GoogleAuth::waitingForBrowser() const { return m_server != nullptr; }

quint16 GoogleAuth::redirectPort() const { return m_server ? m_server->serverPort() : 0; }

void GoogleAuth::setBusy(bool b)
{
    if (m_busy == b)
        return;
    m_busy = b;
    Q_EMIT busyChanged();
}

void GoogleAuth::setError(const QString &e)
{
    if (m_lastError == e)
        return;
    m_lastError = e;
    Q_EMIT lastErrorChanged();
}

void GoogleAuth::setSignedIn(bool s)
{
    if (m_signedIn == s)
        return;
    m_signedIn = s;
    Q_EMIT signedInChanged();
}

void GoogleAuth::restore()
{
    if (!m_settings->hasGoogleClient())
        return;
    setBusy(true);
    m_store->load([this](const QString &token) {
        if (token.isEmpty()) {
            setBusy(false);
            return;
        }
        m_refreshToken = token;
        refresh([this](bool ok) {
            setBusy(false);
            if (ok)
                fetchAccount();
        });
    });
}

void GoogleAuth::signIn()
{
    setError(QString());
    if (!m_settings->hasGoogleClient()) {
        setError(tr("No Google OAuth client is configured. Add a client ID in Settings › Google Drive."));
        return;
    }
    stopServer();
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::LocalHost, 0)) {
        setError(tr("Could not start the local sign-in listener: %1").arg(m_server->errorString()));
        stopServer();
        return;
    }
    connect(m_server, &QTcpServer::newConnection, this, &GoogleAuth::onConnection);
    m_verifier = oauth::generateVerifier();
    m_state = oauth::randomState();
    m_redirectUri = QStringLiteral("http://127.0.0.1:%1").arg(m_server->serverPort());

    QUrlQuery q;
    q.addQueryItem(QStringLiteral("client_id"), m_settings->googleClientId());
    q.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    q.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    q.addQueryItem(QStringLiteral("scope"), QStringLiteral("%1 %2").arg(QLatin1String(drive::ScopeReadOnly), QLatin1String(drive::ScopeAppData)));
    q.addQueryItem(QStringLiteral("code_challenge"), oauth::challengeFor(m_verifier));
    q.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    q.addQueryItem(QStringLiteral("state"), m_state);
    q.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    q.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    m_authUrl = authEndpoint;
    m_authUrl.setQuery(q);
    m_timeout.start(signInTimeoutMs);
    setBusy(true);
    Q_EMIT busyChanged();
    Q_EMIT openUrlRequested(m_authUrl);
}

void GoogleAuth::cancelSignIn()
{
    stopServer();
    m_timeout.stop();
    setBusy(false);
    Q_EMIT busyChanged();
}

void GoogleAuth::stopServer()
{
    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
}

void GoogleAuth::onConnection()
{
    if (!m_server)
        return;
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        socket->setParent(this); // outlive the server, which is deleted right after the callback
        auto buffer = std::make_shared<QByteArray>();
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer] {
            buffer->append(socket->readAll());
            if (buffer->size() > 16384) {
                socket->abort();
                return;
            }
            if (buffer->contains("\r\n\r\n"))
                handleCallback(socket, *buffer);
        });
    }
}

void GoogleAuth::handleCallback(QTcpSocket *socket, const QByteArray &head)
{
    const QUrl target = oauth::requestTarget(head);
    const QUrlQuery q(target);
    if (!target.isValid() || (!q.hasQueryItem(QStringLiteral("code")) && !q.hasQueryItem(QStringLiteral("error")))) {
        // e.g. /favicon.ico — answer and keep waiting.
        socket->write("HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        socket->disconnectFromHost();
        return;
    }
    const QString state = q.queryItemValue(QStringLiteral("state"), QUrl::FullyDecoded);
    const QString code = q.queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded);
    const QString error = q.queryItemValue(QStringLiteral("error"), QUrl::FullyDecoded);
    const bool ok = error.isEmpty() && !code.isEmpty() && state == m_state;
    socket->write(callbackPage(ok));
    socket->disconnectFromHost();
    stopServer();
    m_timeout.stop();
    Q_EMIT busyChanged();
    if (!ok) {
        setBusy(false);
        if (error == QLatin1String("access_denied"))
            setError(tr("Access to Google Drive was not granted."));
        else if (state != m_state)
            setError(tr("Sign-in response did not match the request. Please try again."));
        else
            setError(tr("Google sign-in failed: %1").arg(error));
        return;
    }
    exchangeCode(code);
}

void GoogleAuth::exchangeCode(const QString &code)
{
    QNetworkRequest req(tokenEndpoint);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/x-www-form-urlencoded"));
    QList<QPair<QString, QString>> form = {{QStringLiteral("code"), code},
                                           {QStringLiteral("client_id"), m_settings->googleClientId()},
                                           {QStringLiteral("redirect_uri"), m_redirectUri},
                                           {QStringLiteral("grant_type"), QStringLiteral("authorization_code")},
                                           {QStringLiteral("code_verifier"), m_verifier}};
    if (!m_settings->googleClientSecret().isEmpty())
        form.append({QStringLiteral("client_secret"), m_settings->googleClientSecret()});
    QNetworkReply *reply = m_nam->post(req, formBody(form));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        handleTokenResponse(reply->readAll(), status, false, [this](bool ok) {
            setBusy(false);
            if (ok)
                fetchAccount();
        });
    });
}

void GoogleAuth::refresh(std::function<void(bool)> done)
{
    if (m_refreshToken.isEmpty() || !m_settings->hasGoogleClient()) {
        done(false);
        return;
    }
    m_refreshWaiters.append(std::move(done));
    if (m_refreshWaiters.size() > 1)
        return; // a refresh is already in flight
    QNetworkRequest req(tokenEndpoint);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/x-www-form-urlencoded"));
    QList<QPair<QString, QString>> form = {{QStringLiteral("refresh_token"), m_refreshToken},
                                           {QStringLiteral("client_id"), m_settings->googleClientId()},
                                           {QStringLiteral("grant_type"), QStringLiteral("refresh_token")}};
    if (!m_settings->googleClientSecret().isEmpty())
        form.append({QStringLiteral("client_secret"), m_settings->googleClientSecret()});
    QNetworkReply *reply = m_nam->post(req, formBody(form));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        handleTokenResponse(reply->readAll(), status, true, [this](bool ok) {
            const auto waiters = std::exchange(m_refreshWaiters, {});
            for (const auto &w : waiters)
                w(ok);
        });
    });
}

void GoogleAuth::handleTokenResponse(const QByteArray &body, int status, bool isRefresh, std::function<void(bool)> done)
{
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    const QString access = o.value(QStringLiteral("access_token")).toString();
    if (status < 200 || status >= 300 || access.isEmpty()) {
        const QString err = o.value(QStringLiteral("error")).toString();
        if (isRefresh && (err == QLatin1String("invalid_grant") || err == QLatin1String("unauthorized_client"))) {
            // Refresh token revoked/expired: the user must sign in again.
            m_store->clear();
            resetSession();
            setError(tr("Your Google session has expired. Please sign in again."));
        } else if (status == 0) {
            setError(tr("Could not reach Google. Check your internet connection."));
        } else {
            const QString desc = drive::parseErrorMessage(body);
            setError(tr("Google sign-in failed: %1").arg(desc.isEmpty() ? QString::number(status) : desc));
        }
        done(false);
        return;
    }
    m_accessToken = access;
    const QString refreshToken = o.value(QStringLiteral("refresh_token")).toString();
    if (!refreshToken.isEmpty() && refreshToken != m_refreshToken) {
        m_refreshToken = refreshToken;
        m_store->save(refreshToken);
    }
    const int expiresIn = o.value(QStringLiteral("expires_in")).toInt(3600);
    m_refreshTimer.start(qMax(30, expiresIn - 120) * 1000);
    if (m_drive)
        m_drive->setAccessToken(m_accessToken);
    setError(QString());
    setSignedIn(true);
    Q_EMIT accessTokenChanged();
    done(true);
}

void GoogleAuth::fetchAccount()
{
    if (!m_drive)
        return;
    m_drive->about([this](drive::Result<drive::AccountInfo> r) {
        if (!r.ok)
            return;
        m_accountName = r.value.displayName;
        m_accountEmail = r.value.email;
        m_settings->setValue(QStringLiteral("auth/accountName"), m_accountName);
        m_settings->setValue(QStringLiteral("auth/accountEmail"), m_accountEmail);
        Q_EMIT accountChanged();
    });
}

void GoogleAuth::resetSession()
{
    m_refreshTimer.stop();
    m_accessToken.clear();
    m_refreshToken.clear();
    m_accountName.clear();
    m_accountEmail.clear();
    m_settings->remove(QStringLiteral("auth/accountName"));
    m_settings->remove(QStringLiteral("auth/accountEmail"));
    if (m_drive)
        m_drive->setAccessToken(QString());
    Q_EMIT accountChanged();
    setSignedIn(false);
}

void GoogleAuth::signOut()
{
    const QString token = m_refreshToken.isEmpty() ? m_accessToken : m_refreshToken;
    if (!token.isEmpty() && m_nam) {
        QNetworkRequest req(revokeEndpoint);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/x-www-form-urlencoded"));
        QNetworkReply *reply = m_nam->post(req, formBody({{QStringLiteral("token"), token}}));
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    }
    m_store->clear();
    resetSession();
    setError(QString());
}

} // namespace yomu
