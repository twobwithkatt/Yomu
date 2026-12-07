#pragma once

#include <QWebEngineUrlSchemeHandler>

namespace yomu {

/// Serves yomu:// URLs from the ContentRegistry to Qt WebEngine.
class SchemeHandler : public QWebEngineUrlSchemeHandler
{
    Q_OBJECT
public:
    using QWebEngineUrlSchemeHandler::QWebEngineUrlSchemeHandler;
    /// Must be called before the QGuiApplication is created.
    static void registerScheme();
    void requestStarted(QWebEngineUrlRequestJob *job) override;
};

} // namespace yomu
