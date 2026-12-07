import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Lists the fonts installed on this computer, each previewed in itself.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 48)
    height: Math.min(640, parent.height - 48)
    modal: true
    padding: 0
    title: qsTr("Font")

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.elevated
        border.width: Theme.dark ? 1 : 0
        border.color: Theme.separator
    }
    header: Label {
        text: dialog.title
        padding: 20
        bottomPadding: 6
        font.pointSize: Theme.fontSize * 1.3
        font.weight: Font.Bold
        color: Theme.text
    }

    onOpened: {
        filter.text = ""
        filter.forceActiveFocus()
        const idx = filtered.indexOf(App.settings.fontFamily)
        if (idx >= 0)
            list.positionViewAtIndex(idx + 1, ListView.Center)
    }

    readonly property var filtered: {
        const q = filter.text.trim().toLowerCase()
        const all = App.fontFamilies
        return q.length === 0 ? all : all.filter((f) => f.toLowerCase().indexOf(q) >= 0)
    }

    contentItem: ColumnLayout {
        spacing: 8
        SearchField {
            id: filter
            Layout.fillWidth: true
            Layout.leftMargin: 18
            Layout.rightMargin: 18
            placeholderText: qsTr("Search fonts")
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            // First entry = publisher font (empty family).
            model: [""].concat(dialog.filtered)
            cacheBuffer: 400
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: row
                required property string modelData
                width: list.width
                height: 48
                leftPadding: 20
                rightPadding: 20
                highlighted: App.settings.fontFamily === modelData
                onClicked: {
                    App.settings.fontFamily = modelData
                    dialog.close()
                }
                contentItem: RowLayout {
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.length > 0 ? row.modelData : qsTr("Original (publisher)")
                        font.family: row.modelData.length > 0 ? row.modelData : Theme.baseFont.family
                        font.pointSize: Theme.fontSize * 1.15
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Label {
                        visible: row.modelData.length > 0
                        text: "Ăn quả nhớ kẻ trồng cây"
                        font.family: row.modelData
                        color: Theme.secondaryText
                        font.pointSize: Theme.fontSize * 0.9
                        elide: Text.ElideRight
                        Layout.maximumWidth: list.width * 0.45
                    }
                    Icon {
                        visible: row.highlighted
                        name: "check"
                        size: 18
                        color: Theme.accent
                    }
                }
            }
        }
    }
}
