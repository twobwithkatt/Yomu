#include "LanguageManager.h"

#include "app/AppSettings.h"
#include "util/JsonTranslator.h"

#include <QCoreApplication>
#include <QLocale>
#include <QQmlEngine>

namespace yomu {

LanguageManager::LanguageManager(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(m_settings, &AppSettings::languageChanged, this, &LanguageManager::apply);
}

LanguageManager::~LanguageManager() = default;

QString LanguageManager::resolve(const QString &setting)
{
    if (setting == QLatin1String("vi") || setting == QLatin1String("en"))
        return setting;
    for (const QString &lang : QLocale::system().uiLanguages()) {
        if (lang.startsWith(QLatin1String("vi")))
            return QStringLiteral("vi");
    }
    return QStringLiteral("en");
}

void LanguageManager::apply()
{
    const QString lang = resolve(m_settings->language());
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator);
        delete m_translator;
        m_translator = nullptr;
    }
    // English is the source language; its catalog only carries plural forms.
    m_translator = new JsonTranslator(this);
    if (m_translator->loadFile(QStringLiteral(":/i18n/%1.json").arg(lang)))
        QCoreApplication::installTranslator(m_translator);
    QLocale::setDefault(QLocale(lang == QLatin1String("vi") ? QLocale::Vietnamese : QLocale::English));
    m_effective = lang;
    if (m_engine)
        m_engine->retranslate();
    Q_EMIT languageApplied();
}

} // namespace yomu
