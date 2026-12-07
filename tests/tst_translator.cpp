#include "util/JsonTranslator.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTest>

using namespace yomu;

namespace {

const QString SourceDir = QStringLiteral(YOMU_SOURCE_DIR);

/// Every string literal passed to qsTr()/tr()/QT_TR_NOOP() in the app sources.
QSet<QString> translatableStrings()
{
    QSet<QString> out;
    static const QRegularExpression re(QStringLiteral(R"re((?:qsTr|\btr|QT_TR_NOOP)\(\s*(?:QStringLiteral\()?"((?:[^"\\]|\\.)*)")re"));
    for (const QString &dir : {QStringLiteral("/src/app"), QStringLiteral("/src/core/app"), QStringLiteral("/src/core/auth")}) {
    QDirIterator it(SourceDir + dir, {QStringLiteral("*.qml"), QStringLiteral("*.cpp"), QStringLiteral("*.js")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFile f(it.next());
        if (it.fileName() == QLatin1String("reader.js")) // runs inside the page, no translations
            continue;
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString text = QString::fromUtf8(f.readAll());
        auto m = re.globalMatch(text);
        while (m.hasNext()) {
            QString s = m.next().captured(1);
            s.replace(QLatin1String("\\\""), QLatin1String("\""));
            s.replace(QLatin1String("\\n"), QLatin1String("\n"));
            s.replace(QLatin1String("\\\\"), QLatin1String("\\"));
            out.insert(s);
        }
    }
    }
    return out;
}

} // namespace

class TestTranslator : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void loadsJson()
    {
        JsonTranslator t;
        QString error;
        QVERIFY2(t.loadJson(R"({"language":"vi","strings":{"Library":"Thư viện","Empty":""}})", &error), qPrintable(error));
        QCOMPARE(t.languageCode(), QStringLiteral("vi"));
        QCOMPARE(t.count(), 1); // empty translations ignored
        QVERIFY(!t.isEmpty());
        QCOMPARE(t.translate("Ctx", "Library"), QStringLiteral("Thư viện"));
        QCOMPARE(t.translate("Other", "Library"), QStringLiteral("Thư viện")); // context-free
        QVERIFY(t.translate("Ctx", "Missing").isEmpty());
        QVERIFY(t.translate("Ctx", nullptr).isEmpty());
    }

    void rejectsInvalidJson()
    {
        JsonTranslator t;
        QString error;
        QVERIFY(!t.loadJson("{broken", &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!t.loadFile(QStringLiteral("/no/such/file.json"), &error));
    }

    void installsIntoApplication()
    {
        JsonTranslator t;
        QVERIFY(t.loadJson(R"js({"language":"vi","strings":{"%n book(s)":"%n cuốn sách","Settings":"Cài đặt"}})js"));
        QVERIFY(QCoreApplication::installTranslator(&t));
        QCOMPARE(QCoreApplication::translate("Main", "Settings"), QStringLiteral("Cài đặt"));
        QCOMPARE(QCoreApplication::translate("Main", "%n book(s)", nullptr, 3), QStringLiteral("3 cuốn sách"));
        QCoreApplication::removeTranslator(&t);
        QCOMPARE(QCoreApplication::translate("Main", "Settings"), QStringLiteral("Settings"));
    }

    void pluralForms()
    {
        JsonTranslator t;
        QVERIFY(t.loadJson(R"js({"language":"en","strings":{"%n book(s)":{"one":"%n book","other":"%n books"}}})js"));
        QVERIFY(QCoreApplication::installTranslator(&t));
        QCOMPARE(QCoreApplication::translate("X", "%n book(s)", nullptr, 1), QStringLiteral("1 book"));
        QCOMPARE(QCoreApplication::translate("X", "%n book(s)", nullptr, 0), QStringLiteral("0 books"));
        QCOMPARE(QCoreApplication::translate("X", "%n book(s)", nullptr, 7), QStringLiteral("7 books"));
        QCoreApplication::removeTranslator(&t);
    }

    void englishCatalogCoversEveryPlural()
    {
        // Every "(s)" source string needs English singular/plural forms.
        JsonTranslator t;
        QString error;
        QVERIFY2(t.loadFile(SourceDir + QStringLiteral("/src/app/i18n/en.json"), &error), qPrintable(error));
        QStringList missing;
        for (const QString &s : translatableStrings()) {
            if (s.contains(QLatin1String("(s)")) && !t.contains(s))
                missing << s;
        }
        QVERIFY2(missing.isEmpty(), qPrintable(missing.join(QStringLiteral(", "))));
    }

    void vietnameseCatalogIsValid()
    {
        JsonTranslator t;
        QString error;
        QVERIFY2(t.loadFile(SourceDir + QStringLiteral("/src/app/i18n/vi.json"), &error), qPrintable(error));
        QCOMPARE(t.languageCode(), QStringLiteral("vi"));
        // Placeholders must survive translation.
        static const QRegularExpression placeholder(QStringLiteral("%(?:\\d+|n)"));
        for (const QString &src : t.sources()) {
            QSet<QString> a, b;
            for (auto m = placeholder.globalMatch(src); m.hasNext();)
                a.insert(m.next().captured());
            const QString tr = t.translate("", src.toUtf8().constData());
            for (auto m = placeholder.globalMatch(tr); m.hasNext();)
                b.insert(m.next().captured());
            QVERIFY2(a == b, qPrintable(QStringLiteral("Placeholder mismatch: \"%1\" -> \"%2\"").arg(src, tr)));
        }
    }

    void everyUiStringIsTranslated()
    {
        JsonTranslator t;
        QVERIFY(t.loadFile(SourceDir + QStringLiteral("/src/app/i18n/vi.json")));
        const QSet<QString> strings = translatableStrings();
        QVERIFY2(strings.size() > 0 || !QFile::exists(SourceDir + QStringLiteral("/src/app/qml/Main.qml")),
                 "no translatable strings found");
        QStringList missing;
        for (const QString &s : strings) {
            if (!t.contains(s))
                missing << s;
        }
        missing.sort();
        QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("Missing Vietnamese translations:\n  ") + missing.join(QStringLiteral("\n  "))));
    }

    void noStaleTranslations()
    {
        JsonTranslator t;
        QVERIFY(t.loadFile(SourceDir + QStringLiteral("/src/app/i18n/vi.json")));
        const QSet<QString> strings = translatableStrings();
        QStringList stale;
        for (const QString &s : t.sources()) {
            if (!strings.contains(s))
                stale << s;
        }
        stale.sort();
        QVERIFY2(stale.isEmpty(), qPrintable(QStringLiteral("Unused translations:\n  ") + stale.join(QStringLiteral("\n  "))));
    }
};

QTEST_GUILESS_MAIN(TestTranslator)
#include "tst_translator.moc"
