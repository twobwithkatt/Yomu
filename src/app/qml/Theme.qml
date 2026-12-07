pragma Singleton
import QtQuick
import org.kde.kirigami as Kirigami
import Yomu.Core

// Shared colors and typography for the library, with separate paper themes for reading.
QtObject {
    id: theme

    readonly property bool dark: App.settings.colorScheme === "dark"
                                 || (App.settings.colorScheme === "system" && Kirigami.Theme.backgroundColor.hslLightness < 0.5)
    readonly property color canvas: dark ? "#201D1B" : "#FBF8F3"
    readonly property color sidebar: dark ? "#292420" : "#F1EBE3"
    readonly property color surface: dark ? "#302A26" : "#FFFDF9"
    readonly property color ink: dark ? "#F6ECE1" : "#281F1A"
    readonly property color secondary: dark ? "#C9B8AA" : "#64564B"
    readonly property color divider: dark ? "#4A4038" : "#DED1C5"
    readonly property color accent: dark ? "#FFB286" : "#963E1E"
    readonly property color accentSurface: dark ? "#482E22" : "#F8E2D3"
    readonly property color primaryButton: dark ? "#FFB286" : "#963E1E"
    readonly property color primaryButtonInk: dark ? "#392017" : "#FFF8F0"
    readonly property string serifFamily: "Noto Serif"
    readonly property real fontSize: Kirigami.Theme.defaultFont.pointSize > 0 ? Kirigami.Theme.defaultFont.pointSize : 10
    readonly property color shadow: dark ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(0, 0, 0, 0.2)

    readonly property var highlightColors: ({
        "yellow": "#FFCC00",
        "green": "#34C759",
        "blue": "#0A84FF",
        "pink": "#FF3787",
        "purple": "#AF52DE"
    })
    readonly property var highlightOrder: ["yellow", "green", "blue", "pink", "purple"]

    /// Bundled monochrome icons (qml/icons/<name>.svg); use with Kirigami.Icon { isMask: true }.
    function icon(name) { return Qt.resolvedUrl("icons/" + name + ".svg") }

    /// Deterministic pleasant color for generated covers.
    function coverColor(seed) {
        let h = 0
        const s = seed || ""
        for (let i = 0; i < s.length; ++i)
            h = (h * 31 + s.charCodeAt(i)) % 360
        return Qt.hsla(h / 360, 0.40, 0.25, 1)
    }

    function readerTheme(id) {
        const list = App.settings.readerThemes
        for (let i = 0; i < list.length; ++i)
            if (list[i].id === id)
                return list[i]
        return list[0]
    }

    function withAlpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
}
