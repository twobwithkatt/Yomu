pragma Singleton
import QtQuick
import org.kde.kirigami as Kirigami
import Yomu.Core

// Yomu-specific design helpers. UI colors and metrics come from Kirigami.Theme / Kirigami.Units;
// this only holds the reader themes, highlight colors, cover colors and bundled icons.
QtObject {
    id: theme

    readonly property bool dark: Kirigami.Theme.backgroundColor.hslLightness < 0.5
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
        return Qt.hsla(h / 360, 0.42, dark ? 0.32 : 0.42, 1)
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
