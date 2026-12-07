#pragma once

#include "reader/ReaderStyle.h"

#include <QObject>
#include <QSettings>
#include <QVariantList>

#include <memory>

namespace yomu {

/// Persistent user preferences exposed to QML.
class AppSettings : public QObject
{
    Q_OBJECT
    // UI
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString colorScheme READ colorScheme WRITE setColorScheme NOTIFY colorSchemeChanged)
    Q_PROPERTY(QString librarySort READ librarySort WRITE setLibrarySort NOTIFY librarySortChanged)
    // Reader
    Q_PROPERTY(QString readerTheme READ readerTheme WRITE setReaderTheme NOTIFY readerStyleChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY readerStyleChanged)
    Q_PROPERTY(double fontSize READ fontSize WRITE setFontSize NOTIFY readerStyleChanged)
    Q_PROPERTY(double lineHeight READ lineHeight WRITE setLineHeight NOTIFY readerStyleChanged)
    Q_PROPERTY(int pageMargin READ pageMargin WRITE setPageMargin NOTIFY readerStyleChanged)
    Q_PROPERTY(bool justify READ justify WRITE setJustify NOTIFY readerStyleChanged)
    Q_PROPERTY(bool hyphenate READ hyphenate WRITE setHyphenate NOTIFY readerStyleChanged)
    Q_PROPERTY(bool boldText READ boldText WRITE setBoldText NOTIFY readerStyleChanged)
    Q_PROPERTY(int pageLayout READ pageLayout WRITE setPageLayout NOTIFY readerStyleChanged)
    Q_PROPERTY(bool pageAnimation READ pageAnimation WRITE setPageAnimation NOTIFY pageAnimationChanged)
    Q_PROPERTY(QVariantList readerThemes READ readerThemes CONSTANT)
    // Drive / sync
    Q_PROPERTY(QString driveFolderId READ driveFolderId WRITE setDriveFolderId NOTIFY driveFolderChanged)
    Q_PROPERTY(QString driveFolderName READ driveFolderName WRITE setDriveFolderName NOTIFY driveFolderChanged)
    Q_PROPERTY(bool autoSync READ autoSync WRITE setAutoSync NOTIFY autoSyncChanged)
    Q_PROPERTY(bool autoDownload READ autoDownload WRITE setAutoDownload NOTIFY autoDownloadChanged)
    Q_PROPERTY(QString googleClientId READ googleClientId WRITE setGoogleClientId NOTIFY googleClientChanged)
    Q_PROPERTY(QString googleClientSecret READ googleClientSecret WRITE setGoogleClientSecret NOTIFY googleClientChanged)
    Q_PROPERTY(bool hasGoogleClient READ hasGoogleClient NOTIFY googleClientChanged)
    Q_PROPERTY(QString deviceName READ deviceName WRITE setDeviceName NOTIFY deviceNameChanged)

public:
    /// @p settings may be null (uses the default QSettings). Takes ownership.
    explicit AppSettings(QSettings *settings = nullptr, QObject *parent = nullptr);
    ~AppSettings() override;

    /// Defaults baked in at build time (CMake YOMU_GOOGLE_CLIENT_*).
    void setBuiltInGoogleClient(const QString &id, const QString &secret);

    QString language() const;
    void setLanguage(const QString &v);
    QString colorScheme() const;
    void setColorScheme(const QString &v);
    QString librarySort() const;
    void setLibrarySort(const QString &v);

    ReaderStyle readerStyle() const;
    void setReaderStyle(const ReaderStyle &style);
    QString readerTheme() const { return readerStyle().themeId; }
    void setReaderTheme(const QString &v);
    QString fontFamily() const { return readerStyle().fontFamily; }
    void setFontFamily(const QString &v);
    double fontSize() const { return readerStyle().fontSize; }
    void setFontSize(double v);
    double lineHeight() const { return readerStyle().lineHeight; }
    void setLineHeight(double v);
    int pageMargin() const { return readerStyle().margin; }
    void setPageMargin(int v);
    bool justify() const { return readerStyle().justify; }
    void setJustify(bool v);
    bool hyphenate() const { return readerStyle().hyphenate; }
    void setHyphenate(bool v);
    bool boldText() const { return readerStyle().boldText; }
    void setBoldText(bool v);
    int pageLayout() const { return int(readerStyle().layout); }
    void setPageLayout(int v);
    bool pageAnimation() const;
    void setPageAnimation(bool v);
    QVariantList readerThemes() const;

    Q_INVOKABLE void increaseFontSize();
    Q_INVOKABLE void decreaseFontSize();
    Q_INVOKABLE void resetReaderStyle();

    QString driveFolderId() const;
    void setDriveFolderId(const QString &v);
    QString driveFolderName() const;
    void setDriveFolderName(const QString &v);
    bool autoSync() const;
    void setAutoSync(bool v);
    bool autoDownload() const;
    void setAutoDownload(bool v);
    QString googleClientId() const;
    void setGoogleClientId(const QString &v);
    QString googleClientSecret() const;
    void setGoogleClientSecret(const QString &v);
    bool hasGoogleClient() const { return !googleClientId().isEmpty(); }
    QString deviceName() const;
    void setDeviceName(const QString &v);

    /// Generic accessors used by the auth layer (token fallback storage).
    QVariant value(const QString &key, const QVariant &fallback = {}) const;
    void setValue(const QString &key, const QVariant &value);
    void remove(const QString &key);
    void sync();

Q_SIGNALS:
    void languageChanged();
    void colorSchemeChanged();
    void librarySortChanged();
    void readerStyleChanged();
    void pageAnimationChanged();
    void driveFolderChanged();
    void autoSyncChanged();
    void autoDownloadChanged();
    void googleClientChanged();
    void deviceNameChanged();

private:
    template<typename F>
    void updateStyle(F &&mutate);

    std::unique_ptr<QSettings> m_settings;
    QString m_builtInClientId;
    QString m_builtInClientSecret;
};

} // namespace yomu
