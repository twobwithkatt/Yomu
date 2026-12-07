#pragma once

#include <QObject>

namespace yomu {

class AppSettings;

/// Applies the light/dark preference through KColorScheme so Kirigami and the
/// Breeze (org.kde.desktop) style pick it up. On Plasma, "system" keeps the
/// user's Plasma color scheme; elsewhere it follows the desktop's light/dark hint.
class ColorSchemeController : public QObject
{
    Q_OBJECT
public:
    explicit ColorSchemeController(AppSettings *settings, QObject *parent = nullptr);
    void apply();

private:
    QString schemePath(const QString &name) const;
    AppSettings *m_settings;
    bool m_overridden = false;
};

} // namespace yomu
