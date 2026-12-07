pragma Singleton
import QtQuick
import Yomu.Core

// Design tokens. Light/dark follow the system unless overridden in Settings.
// On KDE (system mode) the accent follows the Plasma color scheme.
QtObject {
    id: theme

    readonly property SystemPalette system: SystemPalette { colorGroup: SystemPalette.Active }

    // Qt >= 6.5 exposes the platform color scheme (portal on GNOME/KDE).
    readonly property bool systemDark: {
        const hints = Qt.styleHints
        if (hints && hints.colorScheme !== undefined && hints.colorScheme !== 0)
            return hints.colorScheme === 2 // Qt.ColorScheme.Dark
        return system.window.hslLightness < 0.5
    }
    readonly property bool dark: App.settings.colorScheme === "dark"
                                 || (App.settings.colorScheme === "system" && systemDark)

    readonly property bool useSystemAccent: App.isKde && App.settings.colorScheme === "system"
    readonly property color accent: useSystemAccent ? system.highlight : (dark ? "#FF9F0A" : "#E8710A")
    readonly property color accentText: "#FFFFFF"

    readonly property color window: dark ? "#1C1C1E" : "#F5F5F7"
    readonly property color sidebar: dark ? "#242426" : "#ECECF0"
    readonly property color surface: dark ? "#2C2C2E" : "#FFFFFF"
    readonly property color surfaceAlt: dark ? "#3A3A3C" : "#F2F2F5"
    readonly property color elevated: dark ? "#323234" : "#FFFFFF"
    readonly property color text: dark ? "#F5F5F7" : "#1D1D1F"
    readonly property color secondaryText: dark ? "#A1A1A6" : "#6E6E73"
    readonly property color tertiaryText: dark ? "#6C6C70" : "#A1A1A6"
    readonly property color separator: dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0, 0, 0, 0.08)
    readonly property color hover: dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.045)
    readonly property color pressed: dark ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(0, 0, 0, 0.09)
    readonly property color selected: Qt.rgba(accent.r, accent.g, accent.b, dark ? 0.24 : 0.14)
    readonly property color shadow: dark ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(0, 0, 0, 0.18)
    readonly property color danger: dark ? "#FF453A" : "#E5352B"
    readonly property color success: dark ? "#30D158" : "#28A745"
    readonly property color scrim: Qt.rgba(0, 0, 0, dark ? 0.5 : 0.28)

    readonly property int radiusSmall: 6
    readonly property int radius: 10
    readonly property int radiusLarge: 16
    readonly property int spacing: 8
    readonly property int pageMargin: 36

    readonly property font baseFont: Qt.application.font
    readonly property real fontSize: Math.max(10, baseFont.pointSize > 0 ? baseFont.pointSize : 10)
    readonly property string serifFamily: "Noto Serif"

    readonly property int animationFast: 120
    readonly property int animationNormal: 220

    readonly property var highlightColors: ({
        "yellow": "#FFCC00",
        "green": "#34C759",
        "blue": "#0A84FF",
        "pink": "#FF3787",
        "purple": "#AF52DE"
    })
    readonly property var highlightOrder: ["yellow", "green", "blue", "pink", "purple"]

    function icon(name) { return Qt.resolvedUrl("icons/" + name + ".svg") }

    // Deterministic pleasant color for generated covers.
    function coverColor(seed) {
        let h = 0
        const s = seed || ""
        for (let i = 0; i < s.length; ++i)
            h = (h * 31 + s.charCodeAt(i)) % 360
        return Qt.hsla(h / 360, 0.42, dark ? 0.32 : 0.42, 1)
    }

    function readerTheme(id) {
        const list = App.settings.readerThemes
        for (let i = 0; i < list.length; ++i)
            if (list[i].id === id)
                return list[i]
        return list[0]
    }
}
