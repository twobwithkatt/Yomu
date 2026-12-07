#pragma once

#include <QObject>
#include <QPointer>

#include <QQmlEngine>

namespace yomu {

class AppSettings;
class JsonTranslator;

/// Switches the UI language at runtime (English source strings, Vietnamese catalog).
class LanguageManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString effectiveLanguage READ effectiveLanguage NOTIFY languageApplied)
public:
    LanguageManager(AppSettings *settings, QObject *parent = nullptr);
    ~LanguageManager() override;

    void setEngine(QQmlEngine *engine) { m_engine = engine; }
    QString effectiveLanguage() const { return m_effective; }
    /// "vi" or "en" for a settings value ("system" resolves through the locale).
    static QString resolve(const QString &setting);

    void apply();

Q_SIGNALS:
    void languageApplied();

private:
    AppSettings *m_settings;
    QPointer<QQmlEngine> m_engine;
    JsonTranslator *m_translator = nullptr;
    QString m_effective;
};

} // namespace yomu
