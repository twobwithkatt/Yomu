#include "AppSettings.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>
#include <QVariantMap>

namespace yomu {

namespace {
const QString KeyStyle = QStringLiteral("reader/style");
const QStringList Languages = {QStringLiteral("system"), QStringLiteral("en"), QStringLiteral("vi")};
const QStringList Schemes = {QStringLiteral("system"), QStringLiteral("light"), QStringLiteral("dark")};
const QStringList Sorts = {QStringLiteral("recent"), QStringLiteral("title"), QStringLiteral("author"),
                           QStringLiteral("added"), QStringLiteral("progress")};
} // namespace

AppSettings::AppSettings(QSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings ? settings : new QSettings())
{
}

AppSettings::~AppSettings() = default;

void AppSettings::setBuiltInGoogleClient(const QString &id, const QString &secret)
{
    m_builtInClientId = id;
    m_builtInClientSecret = secret;
    Q_EMIT googleClientChanged();
}

QVariant AppSettings::value(const QString &key, const QVariant &fallback) const { return m_settings->value(key, fallback); }
void AppSettings::setValue(const QString &key, const QVariant &value) { m_settings->setValue(key, value); }
void AppSettings::remove(const QString &key) { m_settings->remove(key); }
void AppSettings::sync() { m_settings->sync(); }

QString AppSettings::language() const
{
    const QString v = m_settings->value(QStringLiteral("ui/language"), QStringLiteral("system")).toString();
    return Languages.contains(v) ? v : QStringLiteral("system");
}

void AppSettings::setLanguage(const QString &v)
{
    if (!Languages.contains(v) || v == language())
        return;
    m_settings->setValue(QStringLiteral("ui/language"), v);
    Q_EMIT languageChanged();
}

QString AppSettings::colorScheme() const
{
    const QString v = m_settings->value(QStringLiteral("ui/colorScheme"), QStringLiteral("system")).toString();
    return Schemes.contains(v) ? v : QStringLiteral("system");
}

void AppSettings::setColorScheme(const QString &v)
{
    if (!Schemes.contains(v) || v == colorScheme())
        return;
    m_settings->setValue(QStringLiteral("ui/colorScheme"), v);
    Q_EMIT colorSchemeChanged();
}

QString AppSettings::librarySort() const
{
    const QString v = m_settings->value(QStringLiteral("ui/librarySort"), QStringLiteral("recent")).toString();
    return Sorts.contains(v) ? v : QStringLiteral("recent");
}

void AppSettings::setLibrarySort(const QString &v)
{
    if (!Sorts.contains(v) || v == librarySort())
        return;
    m_settings->setValue(QStringLiteral("ui/librarySort"), v);
    Q_EMIT librarySortChanged();
}

ReaderStyle AppSettings::readerStyle() const
{
    const QByteArray json = m_settings->value(KeyStyle).toByteArray();
    if (json.isEmpty())
        return ReaderStyle();
    return ReaderStyle::fromJson(QJsonDocument::fromJson(json).object());
}

void AppSettings::setReaderStyle(const ReaderStyle &style)
{
    const ReaderStyle s = style.clamped();
    if (s == readerStyle())
        return;
    m_settings->setValue(KeyStyle, QJsonDocument(s.toJson()).toJson(QJsonDocument::Compact));
    Q_EMIT readerStyleChanged();
}

template<typename F>
void AppSettings::updateStyle(F &&mutate)
{
    ReaderStyle s = readerStyle();
    mutate(s);
    setReaderStyle(s);
}

void AppSettings::setReaderTheme(const QString &v) { updateStyle([&](ReaderStyle &s) { s.themeId = v; }); }
void AppSettings::setFontFamily(const QString &v) { updateStyle([&](ReaderStyle &s) { s.fontFamily = v; }); }
void AppSettings::setFontSize(double v) { updateStyle([&](ReaderStyle &s) { s.fontSize = v; }); }
void AppSettings::setLineHeight(double v) { updateStyle([&](ReaderStyle &s) { s.lineHeight = v; }); }
void AppSettings::setPageMargin(int v) { updateStyle([&](ReaderStyle &s) { s.margin = v; }); }
void AppSettings::setJustify(bool v) { updateStyle([&](ReaderStyle &s) { s.justify = v; }); }
void AppSettings::setHyphenate(bool v) { updateStyle([&](ReaderStyle &s) { s.hyphenate = v; }); }
void AppSettings::setBoldText(bool v) { updateStyle([&](ReaderStyle &s) { s.boldText = v; }); }
void AppSettings::setPageLayout(int v) { updateStyle([&](ReaderStyle &s) { s.layout = ReaderStyle::Layout(v); }); }

void AppSettings::increaseFontSize() { setFontSize(fontSize() + 1.0); }
void AppSettings::decreaseFontSize() { setFontSize(fontSize() - 1.0); }

void AppSettings::resetReaderStyle()
{
    m_settings->remove(KeyStyle);
    Q_EMIT readerStyleChanged();
}

bool AppSettings::pageAnimation() const { return m_settings->value(QStringLiteral("reader/animation"), true).toBool(); }

void AppSettings::setPageAnimation(bool v)
{
    if (v == pageAnimation())
        return;
    m_settings->setValue(QStringLiteral("reader/animation"), v);
    Q_EMIT pageAnimationChanged();
}

QVariantList AppSettings::readerThemes() const
{
    QVariantList out;
    for (const auto &t : builtInThemes()) {
        out.append(QVariantMap{{QStringLiteral("id"), t.id},
                               {QStringLiteral("name"), t.name},
                               {QStringLiteral("background"), t.background},
                               {QStringLiteral("foreground"), t.foreground},
                               {QStringLiteral("secondary"), t.secondary},
                               {QStringLiteral("dark"), t.dark}});
    }
    return out;
}

QString AppSettings::driveFolderId() const { return m_settings->value(QStringLiteral("drive/folderId")).toString(); }

void AppSettings::setDriveFolderId(const QString &v)
{
    if (v == driveFolderId())
        return;
    m_settings->setValue(QStringLiteral("drive/folderId"), v);
    Q_EMIT driveFolderChanged();
}

QString AppSettings::driveFolderName() const { return m_settings->value(QStringLiteral("drive/folderName")).toString(); }

void AppSettings::setDriveFolderName(const QString &v)
{
    if (v == driveFolderName())
        return;
    m_settings->setValue(QStringLiteral("drive/folderName"), v);
    Q_EMIT driveFolderChanged();
}

bool AppSettings::autoSync() const { return m_settings->value(QStringLiteral("drive/autoSync"), true).toBool(); }

void AppSettings::setAutoSync(bool v)
{
    if (v == autoSync())
        return;
    m_settings->setValue(QStringLiteral("drive/autoSync"), v);
    Q_EMIT autoSyncChanged();
}

bool AppSettings::autoDownload() const { return m_settings->value(QStringLiteral("drive/autoDownload"), false).toBool(); }

void AppSettings::setAutoDownload(bool v)
{
    if (v == autoDownload())
        return;
    m_settings->setValue(QStringLiteral("drive/autoDownload"), v);
    Q_EMIT autoDownloadChanged();
}

QString AppSettings::googleClientId() const
{
    const QString v = m_settings->value(QStringLiteral("google/clientId")).toString().trimmed();
    return v.isEmpty() ? m_builtInClientId : v;
}

void AppSettings::setGoogleClientId(const QString &v)
{
    const QString t = v.trimmed();
    if (t == m_settings->value(QStringLiteral("google/clientId")).toString())
        return;
    m_settings->setValue(QStringLiteral("google/clientId"), t);
    Q_EMIT googleClientChanged();
}

QString AppSettings::googleClientSecret() const
{
    if (m_settings->value(QStringLiteral("google/clientId")).toString().trimmed().isEmpty())
        return m_builtInClientSecret; // secret belongs to the built-in id
    return m_settings->value(QStringLiteral("google/clientSecret")).toString().trimmed();
}

void AppSettings::setGoogleClientSecret(const QString &v)
{
    const QString t = v.trimmed();
    if (t == m_settings->value(QStringLiteral("google/clientSecret")).toString())
        return;
    m_settings->setValue(QStringLiteral("google/clientSecret"), t);
    Q_EMIT googleClientChanged();
}

QString AppSettings::deviceName() const
{
    const QString v = m_settings->value(QStringLiteral("sync/deviceName")).toString();
    return v.isEmpty() ? QSysInfo::machineHostName() : v;
}

void AppSettings::setDeviceName(const QString &v)
{
    if (v == deviceName())
        return;
    m_settings->setValue(QStringLiteral("sync/deviceName"), v.trimmed());
    Q_EMIT deviceNameChanged();
}

} // namespace yomu
