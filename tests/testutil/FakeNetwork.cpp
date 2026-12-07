#include "FakeNetwork.h"

#include <QBuffer>
#include <QTest>
#include <QTimer>

namespace yomu::test {

FakeNam::FakeNam(QObject *parent)
    : QNetworkAccessManager(parent)
{
}

void FakeNam::route(Matcher match, Responder respond) { m_routes.append({std::move(match), std::move(respond)}); }

void FakeNam::route(const QByteArray &method, const QString &urlContains, FakeResponse response)
{
    route(
        [method, urlContains](const RecordedRequest &r) {
            return r.method == method && QUrl::fromPercentEncoding(r.url.toEncoded()).contains(urlContains);
        },
        [response](const RecordedRequest &) { return response; });
}

QNetworkReply *FakeNam::createRequest(Operation op, const QNetworkRequest &request, QIODevice *outgoingData)
{
    RecordedRequest rec;
    switch (op) {
    case GetOperation: rec.method = "GET"; break;
    case PostOperation: rec.method = "POST"; break;
    case PutOperation: rec.method = "PUT"; break;
    case DeleteOperation: rec.method = "DELETE"; break;
    case HeadOperation: rec.method = "HEAD"; break;
    case CustomOperation:
        rec.method = request.attribute(QNetworkRequest::CustomVerbAttribute).toByteArray();
        break;
    default: rec.method = "?"; break;
    }
    rec.url = request.url();
    rec.request = request;
    if (outgoingData)
        rec.body = outgoingData->readAll();
    requests.append(rec);

    FakeResponse resp{404, QByteArray("{\"error\":{\"message\":\"no route\"}}")};
    for (const auto &r : std::as_const(m_routes)) {
        if (r.match(rec)) {
            resp = r.respond(rec);
            break;
        }
    }
    return new FakeReply(rec, resp, this);
}

FakeReply::FakeReply(const RecordedRequest &req, const FakeResponse &resp, QObject *parent)
    : QNetworkReply(parent)
    , m_data(resp.body)
{
    setRequest(req.request);
    setUrl(req.url);
    setOperation(QNetworkAccessManager::GetOperation);
    setAttribute(QNetworkRequest::HttpStatusCodeAttribute, resp.status);
    setHeader(QNetworkRequest::ContentTypeHeader, resp.contentType);
    setHeader(QNetworkRequest::ContentLengthHeader, m_data.size());
    open(QIODevice::ReadOnly);
    if (resp.status >= 400) {
        const auto code = resp.status == 401   ? QNetworkReply::AuthenticationRequiredError
                          : resp.status == 403 ? QNetworkReply::ContentAccessDenied
                          : resp.status == 404 ? QNetworkReply::ContentNotFoundError
                                               : QNetworkReply::UnknownServerError;
        setError(code, QStringLiteral("HTTP %1").arg(resp.status));
    }
    QTimer::singleShot(0, this, [this] {
        Q_EMIT metaDataChanged();
        if (!m_data.isEmpty()) {
            Q_EMIT downloadProgress(m_data.size(), m_data.size());
            Q_EMIT readyRead();
        }
        if (error() != NoError)
            Q_EMIT errorOccurred(error());
        setFinished(true);
        Q_EMIT finished();
    });
}

void FakeReply::abort() {}

qint64 FakeReply::bytesAvailable() const { return (m_data.size() - m_pos) + QIODevice::bytesAvailable(); }

qint64 FakeReply::readData(char *data, qint64 maxSize)
{
    if (m_pos >= m_data.size())
        return -1;
    const qint64 n = qMin(maxSize, qint64(m_data.size()) - m_pos);
    memcpy(data, m_data.constData() + m_pos, size_t(n));
    m_pos += n;
    return n;
}

bool waitFor(const std::function<bool()> &done, int timeoutMs)
{
    return QTest::qWaitFor(done, timeoutMs);
}

} // namespace yomu::test
