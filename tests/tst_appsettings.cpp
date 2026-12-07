#include "app/AppSettings.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace yomu;

class TestAppSettings : public QObject
{
    Q_OBJECT
private:
    QTemporaryDir m_dir;
    QSettings *makeSettings(const QString &name = QStringLiteral("s.ini"))
    {
        return new QSettings(m_dir.filePath(name), QSettings::IniFormat);
    }

private Q_SLOTS:
    void defaults()
    {
        AppSettings s(makeSettings(QStringLiteral("defaults.ini")));
        QCOMPARE(s.language(), QStringLiteral("system"));
        QCOMPARE(s.colorScheme(), QStringLiteral("system"));
        QCOMPARE(s.librarySort(), QStringLiteral("recent"));
        QCOMPARE(s.readerTheme(), QStringLiteral("original"));
        QCOMPARE(s.fontSize(), 19.0);
        QVERIFY(s.justify());
        QVERIFY(s.autoSync());
        QVERIFY(!s.autoDownload());
        QVERIFY(s.pageAnimation());
        QVERIFY(!s.hasGoogleClient());
        QVERIFY(!s.deviceName().isEmpty());
        QCOMPARE(s.readerThemes().size(), qsizetype(builtInThemes().size()));
    }

    void validatesEnums()
    {
        AppSettings s(makeSettings(QStringLiteral("enums.ini")));
        QSignalSpy spy(&s, &AppSettings::languageChanged);
        s.setLanguage(QStringLiteral("vi"));
        QCOMPARE(s.language(), QStringLiteral("vi"));
        s.setLanguage(QStringLiteral("klingon"));
        QCOMPARE(s.language(), QStringLiteral("vi"));
        s.setLanguage(QStringLiteral("vi")); // no change, no signal
        QCOMPARE(spy.count(), 1);
        s.setColorScheme(QStringLiteral("dark"));
        QCOMPARE(s.colorScheme(), QStringLiteral("dark"));
        s.setColorScheme(QStringLiteral("purple"));
        QCOMPARE(s.colorScheme(), QStringLiteral("dark"));
        s.setLibrarySort(QStringLiteral("author"));
        QCOMPARE(s.librarySort(), QStringLiteral("author"));
        s.setLibrarySort(QStringLiteral("random"));
        QCOMPARE(s.librarySort(), QStringLiteral("author"));
    }

    void readerStyleIsClampedAndSignals()
    {
        AppSettings s(makeSettings(QStringLiteral("style.ini")));
        QSignalSpy spy(&s, &AppSettings::readerStyleChanged);
        s.setFontSize(100);
        QCOMPARE(s.fontSize(), ReaderStyle::MaxFontSize);
        s.setFontSize(100); // clamped value unchanged -> no signal
        QCOMPARE(spy.count(), 1);
        s.decreaseFontSize();
        QCOMPARE(s.fontSize(), ReaderStyle::MaxFontSize - 1);
        s.increaseFontSize();
        QCOMPARE(s.fontSize(), ReaderStyle::MaxFontSize);
        s.setReaderTheme(QStringLiteral("night"));
        s.setFontFamily(QStringLiteral("Noto Serif"));
        s.setLineHeight(1.8);
        s.setPageMargin(0);
        s.setJustify(false);
        s.setHyphenate(false);
        s.setBoldText(true);
        s.setPageLayout(2);
        QCOMPARE(s.readerTheme(), QStringLiteral("night"));
        QCOMPARE(s.fontFamily(), QStringLiteral("Noto Serif"));
        QCOMPARE(s.lineHeight(), 1.8);
        QCOMPARE(s.pageMargin(), 0);
        QVERIFY(!s.justify());
        QVERIFY(!s.hyphenate());
        QVERIFY(s.boldText());
        QCOMPARE(s.pageLayout(), 2);
        s.setReaderTheme(QStringLiteral("does-not-exist"));
        QCOMPARE(s.readerTheme(), QStringLiteral("original"));
        s.resetReaderStyle();
        QCOMPARE(s.readerStyle(), ReaderStyle());
    }

    void persists()
    {
        {
            AppSettings s(makeSettings(QStringLiteral("persist.ini")));
            s.setLanguage(QStringLiteral("en"));
            s.setReaderTheme(QStringLiteral("paper"));
            s.setDriveFolderId(QStringLiteral("FOLDER"));
            s.setDriveFolderName(QStringLiteral("Sách"));
            s.setAutoSync(false);
            s.setAutoDownload(true);
            s.setDeviceName(QStringLiteral("  my laptop "));
            s.setPageAnimation(false);
            s.sync();
        }
        AppSettings s(makeSettings(QStringLiteral("persist.ini")));
        QCOMPARE(s.language(), QStringLiteral("en"));
        QCOMPARE(s.readerTheme(), QStringLiteral("paper"));
        QCOMPARE(s.driveFolderId(), QStringLiteral("FOLDER"));
        QCOMPARE(s.driveFolderName(), QStringLiteral("Sách"));
        QVERIFY(!s.autoSync());
        QVERIFY(s.autoDownload());
        QCOMPARE(s.deviceName(), QStringLiteral("my laptop"));
        QVERIFY(!s.pageAnimation());
    }

    void googleClientOverrides()
    {
        AppSettings s(makeSettings(QStringLiteral("google.ini")));
        QSignalSpy spy(&s, &AppSettings::googleClientChanged);
        s.setBuiltInGoogleClient(QStringLiteral("builtin.apps.googleusercontent.com"), QStringLiteral("builtin-secret"));
        QVERIFY(s.hasGoogleClient());
        QCOMPARE(s.googleClientId(), QStringLiteral("builtin.apps.googleusercontent.com"));
        QCOMPARE(s.googleClientSecret(), QStringLiteral("builtin-secret"));
        s.setGoogleClientId(QStringLiteral(" mine.apps.googleusercontent.com "));
        s.setGoogleClientSecret(QStringLiteral("mine-secret"));
        QCOMPARE(s.googleClientId(), QStringLiteral("mine.apps.googleusercontent.com"));
        QCOMPARE(s.googleClientSecret(), QStringLiteral("mine-secret"));
        s.setGoogleClientId(QString());
        QCOMPARE(s.googleClientId(), QStringLiteral("builtin.apps.googleusercontent.com"));
        QCOMPARE(s.googleClientSecret(), QStringLiteral("builtin-secret")); // never pair custom secret with built-in id
        QVERIFY(spy.count() >= 4);
    }

    void genericValues()
    {
        AppSettings s(makeSettings(QStringLiteral("generic.ini")));
        s.setValue(QStringLiteral("auth/x"), 42);
        QCOMPARE(s.value(QStringLiteral("auth/x")).toInt(), 42);
        s.remove(QStringLiteral("auth/x"));
        QVERIFY(!s.value(QStringLiteral("auth/x")).isValid());
    }
};

QTEST_GUILESS_MAIN(TestAppSettings)
#include "tst_appsettings.moc"
