import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// "Themes & Settings" popover: size, theme, font, spacing, margins, layout.
Popup {
    id: popup
    width: 360
    padding: 18
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    background: Rectangle {
        radius: (Kirigami.Units.cornerRadius * 2)
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Theme.withAlpha(Kirigami.Theme.textColor, 0.12)
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.shortDuration }
            NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Kirigami.Units.shortDuration } }

    function themeName(id) {
        switch (id) {
        case "original": return qsTr("Original")
        case "paper": return qsTr("Paper")
        case "calm": return qsTr("Calm")
        case "focus": return qsTr("Focus")
        case "quiet": return qsTr("Quiet")
        case "night": return qsTr("Night")
        case "oled": return qsTr("Black")
        }
        return id
    }

    component SectionTitle: Label {
        color: Kirigami.Theme.disabledTextColor
        font.pointSize: Theme.fontSize * 0.8
        font.weight: Font.Bold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 0.4
    }

    contentItem: ColumnLayout {
        spacing: 14

        // ---- Font size ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            AbstractButton {
                id: smaller
                Layout.fillWidth: true
                implicitHeight: 44
                hoverEnabled: true
                enabled: App.settings.fontSize > 12
                onClicked: App.settings.decreaseFontSize()
                Accessible.name: qsTr("Smaller text")
                background: Rectangle {
                    radius: 10
                    color: smaller.down ? Theme.withAlpha(Kirigami.Theme.textColor, 0.13) : (smaller.hovered ? Theme.withAlpha(Kirigami.Theme.textColor, 0.07) : Kirigami.Theme.alternateBackgroundColor)
                }
                contentItem: Label {
                    text: "A"
                    font.pointSize: Theme.fontSize * 0.95
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: Kirigami.Theme.textColor
                    opacity: smaller.enabled ? 1 : 0.35
                }
            }
            Label {
                Layout.preferredWidth: 56
                horizontalAlignment: Text.AlignHCenter
                text: Math.round(App.settings.fontSize)
                color: Kirigami.Theme.disabledTextColor
            }
            AbstractButton {
                id: bigger
                Layout.fillWidth: true
                implicitHeight: 44
                hoverEnabled: true
                enabled: App.settings.fontSize < 44
                onClicked: App.settings.increaseFontSize()
                Accessible.name: qsTr("Larger text")
                background: Rectangle {
                    radius: 10
                    color: bigger.down ? Theme.withAlpha(Kirigami.Theme.textColor, 0.13) : (bigger.hovered ? Theme.withAlpha(Kirigami.Theme.textColor, 0.07) : Kirigami.Theme.alternateBackgroundColor)
                }
                contentItem: Label {
                    text: "A"
                    font.pointSize: Theme.fontSize * 1.6
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: Kirigami.Theme.textColor
                    opacity: bigger.enabled ? 1 : 0.35
                }
            }
        }

        // ---- Themes ----
        SectionTitle { text: qsTr("Themes") }
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            rowSpacing: 10
            columnSpacing: 6
            Repeater {
                model: App.settings.readerThemes
                delegate: AbstractButton {
                    id: swatch
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 64
                    hoverEnabled: true
                    readonly property bool selected: App.settings.readerTheme === modelData.id
                    onClicked: App.settings.readerTheme = modelData.id
                    Accessible.name: modelData.name
                    contentItem: ColumnLayout {
                        spacing: 4
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 50
                            height: 36
                            radius: 9
                            color: swatch.modelData.background
                            border.width: swatch.selected ? 2.5 : 1
                            border.color: swatch.selected ? Kirigami.Theme.highlightColor : Theme.withAlpha(Kirigami.Theme.textColor, 0.12)
                            Label {
                                anchors.centerIn: parent
                                text: "Aa"
                                color: swatch.modelData.foreground
                                font.family: Theme.serifFamily
                                font.weight: swatch.modelData.id === "focus" ? Font.Bold : Font.Normal
                            }
                            scale: swatch.hovered ? 1.05 : 1
                            Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: popup.themeName(swatch.modelData.id)
                            color: swatch.selected ? Kirigami.Theme.highlightColor : Kirigami.Theme.disabledTextColor
                            font.pointSize: Theme.fontSize * 0.78
                            font.weight: swatch.selected ? Font.DemiBold : Font.Normal
                        }
                    }
                }
            }
        }

        // ---- Font ----
        SectionTitle { text: qsTr("Font") }
        AbstractButton {
            id: fontButton
            Layout.fillWidth: true
            implicitHeight: 42
            hoverEnabled: true
            onClicked: fontPicker.open()
            background: Rectangle {
                radius: 10
                color: fontButton.hovered ? Theme.withAlpha(Kirigami.Theme.textColor, 0.07) : Kirigami.Theme.alternateBackgroundColor
            }
            contentItem: RowLayout {
                spacing: 8
                Item { Layout.preferredWidth: 4 }
                Label {
                    Layout.fillWidth: true
                    text: App.settings.fontFamily.length > 0 ? App.settings.fontFamily : qsTr("Original (publisher)")
                    font.family: App.settings.fontFamily.length > 0 ? App.settings.fontFamily : Kirigami.Theme.defaultFont.family
                    color: Kirigami.Theme.textColor
                    elide: Text.ElideRight
                }
                Icon { name: "chevron-right"; size: 16; color: Kirigami.Theme.disabledTextColor }
                Item { Layout.preferredWidth: 4 }
            }
        }

        // ---- Line spacing ----
        RowLayout {
            Layout.fillWidth: true
            SectionTitle { text: qsTr("Line spacing") }
            Item { Layout.fillWidth: true }
            Label { text: App.settings.lineHeight.toFixed(2); color: Kirigami.Theme.disabledTextColor; font.pointSize: Theme.fontSize * 0.85 }
        }
        Slider {
            Layout.fillWidth: true
            from: 1.0
            to: 2.4
            stepSize: 0.05
            value: App.settings.lineHeight
            onMoved: App.settings.lineHeight = value
        }

        // ---- Margins & layout ----
        SectionTitle { text: qsTr("Margins") }
        SegmentedControl {
            Layout.fillWidth: true
            value: App.settings.pageMargin
            model: [
                { value: 0, label: qsTr("Narrow") },
                { value: 1, label: qsTr("Normal") },
                { value: 2, label: qsTr("Wide") }
            ]
            onActivated: (v) => App.settings.pageMargin = v
        }
        SectionTitle { text: qsTr("Layout") }
        SegmentedControl {
            Layout.fillWidth: true
            value: App.settings.pageLayout
            model: [
                { value: 0, label: qsTr("Auto") },
                { value: 1, label: qsTr("One page") },
                { value: 2, label: qsTr("Two pages") }
            ]
            onActivated: (v) => App.settings.pageLayout = v
        }

        // ---- Toggles ----
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            rowSpacing: 0
            Label { Layout.fillWidth: true; text: qsTr("Justify text"); color: Kirigami.Theme.textColor }
            Switch { checked: App.settings.justify; onToggled: App.settings.justify = checked }
            Label { Layout.fillWidth: true; text: qsTr("Hyphenation"); color: Kirigami.Theme.textColor }
            Switch { checked: App.settings.hyphenate; onToggled: App.settings.hyphenate = checked }
            Label { Layout.fillWidth: true; text: qsTr("Bold text"); color: Kirigami.Theme.textColor }
            Switch { checked: App.settings.boldText; onToggled: App.settings.boldText = checked }
        }
    }

    FontPicker { id: fontPicker }
}
