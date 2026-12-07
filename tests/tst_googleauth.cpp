#include "FakeNetwork.h"
#include "app/AppSettings.h"
#include "auth/GoogleAuth.h"
#include "drive/DriveClient.h"

#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace yomu;
using yomu::test::FakeNam;
using yomu::test::FakeResponse;
using yomu::test::RecordedRequest;

namespace {

struct MemoryStore : TokenStore {
    QString *token;
    explicit MemoryStore(QString *t) : token(t) {}
    void load(std::function<void(const QString &)> done) override { done(*token); }
    void save(const QString &t) override { *token = t; }
    void clear() override { token->clear(); }
};

QUrlQuery formOf(const RecordedRequest &r) { return QUrlQuery(QString::fromUtf8(r.body)); }

} // namespace

class TestGoogleAuth : public QObject
{
    Q_OBJECT
private:
    struct Env {
        QTemporaryDir dir;
        std::unique_ptr<AppSettings> settings;
        FakeNam nam;
        std::unique_ptr<drive::DriveClient> drive;
        QString storedToken;
        std::unique_ptr<GoogleAuth> auth;
        QUrl openedUrl;
        explicit Env(bool withClient = true)
        {
            settings = std::make_unique<AppSettings>(new QSettings(dir.filePath(QStringLiteral("s.ini")), QSettings::IniFormat));
            if (withClient) {
                settings->setGoogleClientId(QStringLiteral("cid.apps.googleusercontent.com"));
                settings->setGoogleClientSecret(QStringLiteral("csecret"));
            }
            drive = std::make_unique<drive::DriveClient>(&nam);
            auth = std::make_unique<GoogleAuth>(settings.get(), drive.get(), &nam, std::make_unique<MemoryStore>(&storedToken));
            auth->tokenEndpoint = QUrl(QStringLiteral("https://oauth.test/token"));
            auth->revokeEndpoint = QUrl(QStringLiteral("https://oauth.test/revoke"));
            QObject::connect(auth.get(), &GoogleAuth::openUrlRequested, auth.get(), [this](const QUrl &u) { openedUrl = u; });
            nam.route("GET", QStringLiteral("/drive/v3/about"),
                      {200, R"({"user":{"displayName":"Hoa","emailAddress":"hoa@example.com"}})"});
        }
        /// Simulates the browser being redirected to the loopback listener.
        QByteArray browserRedirect(const QString &query)
        {
            QTcpSocket socket;
            socket.connectToHost(QHostAddress::LocalHost, auth->redirectPort());
            if (!socket.waitForConnected(2000))
                return {};
            socket.write("GET /?" + query.toUtf8() + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
            QByteArray response;
            test::waitFor([&] {
                response += socket.readAll();
                return response.contains("</html>") || socket.state() == QAbstractSocket::UnconnectedState;
            });
            response += socket.readAll();
            return response;
        }
    };

private Q_SLOTS:
    void pkceRfcVector()
    {
        // RFC 7636 Appendix B
        QCOMPARE(oauth::challengeFor(QStringLiteral("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk")),
                 QStringLiteral("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
        const QString v = oauth::generateVerifier();
        QVERIFY(v.size() >= 43 && v.size() <= 128);
        QVERIFY(QRegularExpression(QStringLiteral("^[A-Za-z0-9_-]+$")).match(v).hasMatch());
        QVERIFY(oauth::generateVerifier() != v);
        QVERIFY(!oauth::randomState().isEmpty());
    }

    void requestTarget()
    {
        const QUrl u = oauth::requestTarget("GET /?code=4%2F0Ab&state=xyz HTTP/1.1\r\nHost: x\r\n\r\n");
        QCOMPARE(QUrlQuery(u).queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded), QStringLiteral("4/0Ab"));
        QVERIFY(!oauth::requestTarget("POST / HTTP/1.1\r\n").isValid());
        QVERIFY(!oauth::requestTarget("garbage").isValid());
    }

    void signInRequiresClient()
    {
        Env env(false);
        env.auth->signIn();
        QVERIFY(!env.auth->lastError().isEmpty());
        QVERIFY(!env.auth->waitingForBrowser());
        QVERIFY(env.openedUrl.isEmpty());
    }

    void fullSignInFlow()
    {
        Env env;
        env.nam.route("POST", QStringLiteral("oauth.test/token"),
                      {200, R"({"access_token":"AT1","refresh_token":"RT1","expires_in":3599,"token_type":"Bearer"})"});
        QSignalSpy signedIn(env.auth.get(), &GoogleAuth::signedInChanged);
        env.auth->signIn();
        QVERIFY(env.auth->busy());
        QVERIFY(env.auth->waitingForBrowser());
        QVERIFY(env.auth->redirectPort() > 0);

        const QUrlQuery q(env.openedUrl);
        QCOMPARE(env.openedUrl.host(), QStringLiteral("accounts.google.com"));
        QCOMPARE(q.queryItemValue(QStringLiteral("client_id")), QStringLiteral("cid.apps.googleusercontent.com"));
        QCOMPARE(q.queryItemValue(QStringLiteral("redirect_uri"), QUrl::FullyDecoded),
                 QStringLiteral("http://127.0.0.1:%1").arg(env.auth->redirectPort()));
        QCOMPARE(q.queryItemValue(QStringLiteral("code_challenge_method")), QStringLiteral("S256"));
        QCOMPARE(q.queryItemValue(QStringLiteral("access_type")), QStringLiteral("offline"));
        QVERIFY(q.queryItemValue(QStringLiteral("scope"), QUrl::FullyDecoded).contains(QStringLiteral("drive.appdata")));
        QVERIFY(q.queryItemValue(QStringLiteral("scope"), QUrl::FullyDecoded).contains(QStringLiteral("drive.readonly")));
        const QString state = q.queryItemValue(QStringLiteral("state"));
        const QString challenge = q.queryItemValue(QStringLiteral("code_challenge"));

        // The browser may ask for a favicon first.
        QTcpSocket fav;
        fav.connectToHost(QHostAddress::LocalHost, env.auth->redirectPort());
        QVERIFY(fav.waitForConnected(2000));
        fav.write("GET /favicon.ico HTTP/1.1\r\n\r\n");
        QVERIFY(test::waitFor([&] { return fav.bytesAvailable() > 0 || fav.state() != QAbstractSocket::ConnectedState; }));
        QVERIFY(env.auth->waitingForBrowser());

        const QByteArray page = env.browserRedirect(QStringLiteral("code=4%2FCODE&state=%1&scope=x").arg(state));
        QVERIFY(page.startsWith("HTTP/1.1 200 OK"));
        QVERIFY(page.contains("Signed in"));
        QVERIFY(test::waitFor([&] { return env.auth->signedIn(); }));
        QCOMPARE(signedIn.count(), 1);
        QVERIFY(!env.auth->waitingForBrowser());
        QCOMPARE(env.auth->accessToken(), QStringLiteral("AT1"));
        QCOMPARE(env.drive->accessToken(), QStringLiteral("AT1"));
        QCOMPARE(env.storedToken, QStringLiteral("RT1"));

        // Token request carried the code, PKCE verifier and secret.
        const RecordedRequest tokenReq = env.nam.requests.at(0);
        const QUrlQuery form = formOf(tokenReq);
        QCOMPARE(form.queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded), QStringLiteral("4/CODE"));
        QCOMPARE(form.queryItemValue(QStringLiteral("grant_type")), QStringLiteral("authorization_code"));
        QCOMPARE(form.queryItemValue(QStringLiteral("client_secret")), QStringLiteral("csecret"));
        QCOMPARE(oauth::challengeFor(form.queryItemValue(QStringLiteral("code_verifier"), QUrl::FullyDecoded)), challenge);

        QVERIFY(test::waitFor([&] { return env.auth->accountEmail() == QLatin1String("hoa@example.com"); }));
        QCOMPARE(env.auth->accountName(), QStringLiteral("Hoa"));
        QVERIFY(test::waitFor([&] { return !env.auth->busy(); }));
    }

    void stateMismatchIsRejected()
    {
        Env env;
        env.auth->signIn();
        const QByteArray page = env.browserRedirect(QStringLiteral("code=abc&state=forged"));
        QVERIFY(page.startsWith("HTTP/1.1 400"));
        QVERIFY(!env.auth->signedIn());
        QVERIFY(!env.auth->lastError().isEmpty());
        QVERIFY(!env.auth->busy());
        QCOMPARE(env.nam.requests.size(), qsizetype(0)); // no token exchange
    }

    void accessDenied()
    {
        Env env;
        env.auth->signIn();
        const QString state = QUrlQuery(env.openedUrl).queryItemValue(QStringLiteral("state"));
        env.browserRedirect(QStringLiteral("error=access_denied&state=%1").arg(state));
        QVERIFY(test::waitFor([&] { return !env.auth->busy(); }));
        QVERIFY(!env.auth->signedIn());
        QVERIFY(env.auth->lastError().contains(QStringLiteral("not granted")));
    }

    void timeoutAndCancel()
    {
        Env env;
        env.auth->signInTimeoutMs = 50;
        env.auth->signIn();
        QVERIFY(env.auth->waitingForBrowser());
        QVERIFY(test::waitFor([&] { return !env.auth->waitingForBrowser(); }, 2000));
        QVERIFY(!env.auth->busy());
        QVERIFY(env.auth->lastError().contains(QStringLiteral("timed out")));
        env.auth->signInTimeoutMs = 60000;
        env.auth->signIn();
        env.auth->cancelSignIn();
        QVERIFY(!env.auth->waitingForBrowser());
        QVERIFY(!env.auth->busy());
    }

    void restoreRefreshesSilently()
    {
        Env env;
        env.storedToken = QStringLiteral("RT-saved");
        env.nam.route("POST", QStringLiteral("oauth.test/token"), {200, R"({"access_token":"AT2","expires_in":3600})"});
        env.auth->restore();
        QVERIFY(test::waitFor([&] { return env.auth->signedIn(); }));
        QCOMPARE(env.auth->accessToken(), QStringLiteral("AT2"));
        QCOMPARE(env.storedToken, QStringLiteral("RT-saved")); // unchanged when Google doesn't rotate it
        const QUrlQuery form = formOf(env.nam.requests.at(0));
        QCOMPARE(form.queryItemValue(QStringLiteral("grant_type")), QStringLiteral("refresh_token"));
        QCOMPARE(form.queryItemValue(QStringLiteral("refresh_token")), QStringLiteral("RT-saved"));
    }

    void restoreWithoutTokenStaysSignedOut()
    {
        Env env;
        env.auth->restore();
        QVERIFY(!env.auth->signedIn());
        QVERIFY(!env.auth->busy());
        QCOMPARE(env.nam.requests.size(), qsizetype(0));
    }

    void revokedRefreshTokenSignsOut()
    {
        Env env;
        env.storedToken = QStringLiteral("RT-old");
        env.nam.route("POST", QStringLiteral("oauth.test/token"),
                      {400, R"({"error":"invalid_grant","error_description":"Token has been expired or revoked."})"});
        env.auth->restore();
        QVERIFY(test::waitFor([&] { return !env.auth->busy(); }));
        QVERIFY(!env.auth->signedIn());
        QVERIFY(env.storedToken.isEmpty());
        QVERIFY(env.auth->lastError().contains(QStringLiteral("sign in again")));
    }

    void concurrentRefreshesShareOneRequest()
    {
        Env env;
        env.storedToken = QStringLiteral("RT");
        env.nam.route("POST", QStringLiteral("oauth.test/token"), {200, R"({"access_token":"AT3","expires_in":3600})"});
        env.auth->restore();
        QVERIFY(test::waitFor([&] { return env.auth->signedIn(); }));
        env.nam.requests.clear();
        int done = 0;
        env.auth->refresh([&](bool ok) { done += ok; });
        env.auth->refresh([&](bool ok) { done += ok; });
        env.auth->refresh([&](bool ok) { done += ok; });
        QVERIFY(test::waitFor([&] { return done == 3; }));
        int tokenRequests = 0;
        for (const auto &r : env.nam.requests)
            tokenRequests += r.url.host() == QLatin1String("oauth.test");
        QCOMPARE(tokenRequests, 1);
    }

    void signOutRevokesAndClears()
    {
        Env env;
        env.storedToken = QStringLiteral("RT");
        env.nam.route("POST", QStringLiteral("oauth.test/token"), {200, R"({"access_token":"AT","expires_in":3600})"});
        env.nam.route("POST", QStringLiteral("oauth.test/revoke"), {200, "{}"});
        env.auth->restore();
        QVERIFY(test::waitFor([&] { return env.auth->signedIn(); }));
        QVERIFY(test::waitFor([&] { return !env.auth->accountName().isEmpty(); }));
        env.auth->signOut();
        QVERIFY(!env.auth->signedIn());
        QVERIFY(env.storedToken.isEmpty());
        QVERIFY(env.auth->accountName().isEmpty());
        QVERIFY(env.drive->accessToken().isEmpty());
        QCOMPARE(env.nam.requests.last().url.path(), QStringLiteral("/revoke"));
        QCOMPARE(formOf(env.nam.requests.last()).queryItemValue(QStringLiteral("token")), QStringLiteral("RT"));
    }

    void settingsTokenStore()
    {
        QTemporaryDir dir;
        AppSettings settings(new QSettings(dir.filePath(QStringLiteral("t.ini")), QSettings::IniFormat));
        SettingsTokenStore store(&settings);
        QString loaded = QStringLiteral("x");
        store.load([&](const QString &t) { loaded = t; });
        QVERIFY(loaded.isEmpty());
        store.save(QStringLiteral("1//refresh-token"));
        store.load([&](const QString &t) { loaded = t; });
        QCOMPARE(loaded, QStringLiteral("1//refresh-token"));
        QVERIFY(!settings.value(QStringLiteral("auth/token")).toString().contains(QStringLiteral("refresh-token")));
        store.clear();
        store.load([&](const QString &t) { loaded = t; });
        QVERIFY(loaded.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestGoogleAuth)
#include "tst_googleauth.moc"
