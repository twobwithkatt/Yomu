#pragma once

#include <QByteArray>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>

#include <functional>

namespace yomu::test {

struct RecordedRequest {
    QByteArray method;
    QUrl url;
    QNetworkRequest request;
    QByteArray body;
};

struct FakeResponse {
    int status = 200;
    QByteArray body;
    QByteArray contentType = "application/json";
};

/// QNetworkAccessManager that never touches the network: each request is
/// answered by the first matching route (or 404).
class FakeNam : public QNetworkAccessManager
{
    Q_OBJECT
public:
    using Matcher = std::function<bool(const RecordedRequest &)>;
    using Responder = std::function<FakeResponse(const RecordedRequest &)>;

    explicit FakeNam(QObject *parent = nullptr);

    void route(Matcher match, Responder respond);
    /// Convenience: match method + substring of the full encoded URL.
    void route(const QByteArray &method, const QString &urlContains, FakeResponse response);

    QList<RecordedRequest> requests;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request, QIODevice *outgoingData) override;

private:
    struct Route {
        Matcher match;
        Responder respond;
    };
    QList<Route> m_routes;
};

class FakeReply : public QNetworkReply
{
    Q_OBJECT
public:
    FakeReply(const RecordedRequest &req, const FakeResponse &resp, QObject *parent);
    void abort() override;
    qint64 bytesAvailable() const override;
    bool isSequential() const override { return true; }

protected:
    qint64 readData(char *data, qint64 maxSize) override;

private:
    QByteArray m_data;
    qint64 m_pos = 0;
};

/// Spins the event loop until @p done returns true or timeout.
bool waitFor(const std::function<bool()> &done, int timeoutMs = 5000);

} // namespace yomu::test
