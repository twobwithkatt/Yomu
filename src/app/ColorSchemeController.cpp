#include "ColorSchemeController.h"

#include "app/AppSettings.h"

#include <KColorScheme>
#include <KSharedConfig>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QStyleHints>

namespace yomu {

ColorSchemeController::ColorSchemeController(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(m_settings, &AppSettings::colorSchemeChanged, this, &ColorSchemeController::apply);
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (m_settings->colorScheme() == QLatin1String("system"))
            apply();
    });
}

QString ColorSchemeController::schemePath(const QString &name) const
{
    // KConfig needs a real file: copy the bundled scheme to the cache once.
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/color-schemes");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + name + QStringLiteral(".colors");
    QFile source(QStringLiteral(":/colors/") + name + QStringLiteral(".colors"));
    if (source.open(QIODevice::ReadOnly)) {
        const QByteArray data = source.readAll();
        QFile target(path);
        if (!target.exists() || (target.open(QIODevice::ReadOnly) && target.readAll() != data)) {
            target.close();
            if (target.open(QIODevice::WriteOnly | QIODevice::Truncate))
                target.write(data);
        }
    }
    return path;
}

void ColorSchemeController::apply()
{
    const QString mode = m_settings->colorScheme();
    const bool plasma = qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QLatin1String("KDE"), Qt::CaseInsensitive);

    if (mode == QLatin1String("system") && plasma) {
        // Follow the Plasma color scheme (kdeglobals).
        if (m_overridden) {
            qApp->setProperty("KDE_COLOR_SCHEME_PATH", QVariant());
            qApp->setPalette(KColorScheme::createApplicationPalette(KSharedConfig::openConfig()));
            m_overridden = false;
        }
        return;
    }

    bool dark = mode == QLatin1String("dark");
    if (mode == QLatin1String("system"))
        dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    const QString path = schemePath(dark ? QStringLiteral("YomuDark") : QStringLiteral("YomuLight"));
    qApp->setProperty("KDE_COLOR_SCHEME_PATH", path);
    qApp->setPalette(KColorScheme::createApplicationPalette(KSharedConfig::openConfig(path)));
    m_overridden = true;
}

} // namespace yomu
