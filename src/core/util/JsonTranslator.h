#pragma once

#include <QHash>
#include <QString>
#include <QTranslator>

namespace yomu {

/// QTranslator backed by a simple JSON map { "strings": { "English": "Bản dịch" } }.
/// Context is ignored, so the same English source string has one translation
/// app-wide. Works with qsTr()/tr() and QQmlEngine::retranslate().
/// Plurals: a value may be { "one": "%n book", "other": "%n books" }; the form
/// is chosen from the n argument of tr() (Qt substitutes %n afterwards).
class JsonTranslator : public QTranslator
{
    Q_OBJECT
public:
    explicit JsonTranslator(QObject *parent = nullptr);

    bool loadJson(const QByteArray &json, QString *error = nullptr);
    bool loadFile(const QString &path, QString *error = nullptr);

    QString translate(const char *context, const char *sourceText, const char *disambiguation = nullptr,
                      int n = -1) const override;
    bool isEmpty() const override;
    QString languageCode() const { return m_language; }

    int count() const { return int(m_strings.size()); }
    bool contains(const QString &source) const { return m_strings.contains(source); }
    QStringList sources() const { return m_strings.keys(); }

private:
    QString m_language;
    QHash<QString, QString> m_strings;
    QHash<QString, QString> m_singular; ///< "one" forms of plural entries
};

} // namespace yomu
