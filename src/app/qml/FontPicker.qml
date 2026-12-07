import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import Yomu
import Yomu.Core

// Lists the fonts installed on this computer, each previewed in itself.
Kirigami.Dialog {
    id: dialog
    parent: QQC2.Overlay.overlay
    title: qsTr("Font")
    preferredWidth: Kirigami.Units.gridUnit * 26
    preferredHeight: Kirigami.Units.gridUnit * 34
    padding: 0
    standardButtons: Kirigami.Dialog.Close

    readonly property var filtered: {
        const q = filter.text.trim().toLowerCase()
        const all = App.fontFamilies
        return q.length === 0 ? all : all.filter((f) => f.toLowerCase().indexOf(q) >= 0)
    }

    onOpened: {
        filter.text = ""
        filter.forceActiveFocus()
        const idx = filtered.indexOf(App.settings.fontFamily)
        if (idx >= 0)
            list.positionViewAtIndex(idx + 1, ListView.Center)
    }

    ColumnLayout {
        spacing: 0
        Kirigami.SearchField {
            id: filter
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing
            delaySearch: false
            placeholderText: qsTr("Search fonts")
        }
        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: list
                clip: true
                // First entry = publisher font (empty family).
                model: [""].concat(dialog.filtered)
                cacheBuffer: 400
                delegate: Delegates.RoundedItemDelegate {
                    id: row
                    required property string modelData
                    required property int index
                    width: ListView.view.width
                    text: modelData.length > 0 ? modelData : qsTr("Original (publisher)")
                    highlighted: App.settings.fontFamily === modelData
                    onClicked: {
                        App.settings.fontFamily = modelData
                        dialog.close()
                    }
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.largeSpacing
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: row.text
                            font.family: row.modelData.length > 0 ? row.modelData : Kirigami.Theme.defaultFont.family
                            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.15
                            elide: Text.ElideRight
                        }
                        QQC2.Label {
                            visible: row.modelData.length > 0
                            text: "Ăn quả nhớ kẻ trồng cây"
                            font.family: row.modelData
                            color: Kirigami.Theme.disabledTextColor
                            elide: Text.ElideRight
                            Layout.maximumWidth: list.width * 0.45
                        }
                        Kirigami.Icon {
                            visible: row.highlighted
                            source: Theme.icon("check")
                            isMask: true
                            color: Kirigami.Theme.highlightColor
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                        }
                    }
                }
            }
        }
    }
}
