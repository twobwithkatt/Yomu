#include "SchemeHandler.h"

#include "reader/ContentRegistry.h"

#include <QBuffer>
#include <QWebEngineUrlRequestJob>
#include <QWebEngineUrlScheme>

namespace yomu {

void SchemeHandler::registerScheme()
{
    QWebEngineUrlScheme scheme(ContentRegistry::scheme().toLatin1());
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme | QWebEngineUrlScheme::LocalScheme
                    | QWebEngineUrlScheme::LocalAccessAllowed | QWebEngineUrlScheme::CorsEnabled
                    | QWebEngineUrlScheme::ContentSecurityPolicyIgnored);
    QWebEngineUrlScheme::registerScheme(scheme);
}

void SchemeHandler::requestStarted(QWebEngineUrlRequestJob *job)
{
    if (job->requestMethod() != "GET") {
        job->fail(QWebEngineUrlRequestJob::RequestDenied);
        return;
    }
    const auto response = ContentRegistry::instance().fetch(job->requestUrl());
    if (response.status == 403) {
        job->fail(QWebEngineUrlRequestJob::RequestDenied);
        return;
    }
    if (response.status != 200) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }
    auto *buffer = new QBuffer(job);
    buffer->setData(response.data);
    buffer->open(QIODevice::ReadOnly);
    job->reply(response.mimeType, buffer);
}

} // namespace yomu
