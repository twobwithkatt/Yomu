#include "JsonTranslator.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace yomu {

JsonTranslator::JsonTranslator(QObject *parent)
    : QTranslator(parent)
{
}

bool JsonTranslator::loadJson(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = pe.errorString();
        return false;
    }
    const QJsonObject root = doc.object();
    m_language = root.value(QStringLiteral("language")).toString();
    m_strings.clear();
    m_singular.clear();
    const QJsonObject strings = root.value(QStringLiteral("strings")).toObject();
    for (auto it = strings.begin(); it != strings.end(); ++it) {
        if (it.value().isObject()) {
            const QJsonObject forms = it.value().toObject();
            const QString other = forms.value(QStringLiteral("other")).toString();
            const QString one = forms.value(QStringLiteral("one")).toString(other);
            if (!other.isEmpty()) {
                m_strings.insert(it.key(), other);
                m_singular.insert(it.key(), one);
            }
            continue;
        }
        const QString value = it.value().toString();
        if (!value.isEmpty())
            m_strings.insert(it.key(), value);
    }
    return true;
}

bool JsonTranslator::loadFile(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return loadJson(f.readAll(), error);
}

QString JsonTranslator::translate(const char *context, const char *sourceText, const char *disambiguation, int n) const
{
    Q_UNUSED(context)
    Q_UNUSED(disambiguation)
    if (!sourceText)
        return {};
    const QString key = QString::fromUtf8(sourceText);
    if (n == 1) {
        const auto it = m_singular.constFind(key);
        if (it != m_singular.constEnd())
            return it.value();
    }
    return m_strings.value(key);
}

bool JsonTranslator::isEmpty() const { return m_strings.isEmpty(); }

} // namespace yomu
