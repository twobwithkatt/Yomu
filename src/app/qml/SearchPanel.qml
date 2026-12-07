import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// Right drawer: full-text search (accent- and case-insensitive).
Drawer {
    id: drawer
    property ReaderSession session
    // Colors of the current reading theme.
    property color pageColor: Kirigami.Theme.backgroundColor
    property color inkColor: Kirigami.Theme.textColor
    property color mutedInk: Kirigami.Theme.disabledTextColor
    width: Math.min(400, parent.width * 0.85)
    height: parent.height
    edge: Qt.RightEdge
    modal: true
    // Native controls inside follow the reading theme.
    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.backgroundColor: drawer.pageColor
    Kirigami.Theme.alternateBackgroundColor: Qt.tint(drawer.pageColor, Qt.rgba(drawer.inkColor.r, drawer.inkColor.g, drawer.inkColor.b, 0.06))
    Kirigami.Theme.textColor: drawer.inkColor
    Kirigami.Theme.disabledTextColor: Qt.rgba(drawer.inkColor.r, drawer.inkColor.g, drawer.inkColor.b, 0.6)
    padding: 0
    background: Rectangle { color: drawer.pageColor }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.3) }

    function query(text) {
        field.text = text
        drawer.session.search(text)
    }

    onOpened: {
        field.forceActiveFocus()
        field.selectAll()
    }

    function escapeHtml(s) {
        return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    Timer {
        id: searchDelay
        interval: 300
        onTriggered: drawer.session.search(field.text)
    }

    contentItem: ColumnLayout {
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.bottomMargin: 0
            Kirigami.SearchField {
                id: field
                Layout.fillWidth: true
                delaySearch: false
                placeholderText: qsTr("Search in book")
                onTextChanged: searchDelay.restart()
                onAccepted: drawer.session.search(text)
            }
            IconButton {
                iconName: "close"
                iconColor: drawer.inkColor
                tip: qsTr("Close")
                onClicked: drawer.close()
            }
        }

        Label {
            Layout.leftMargin: 18
            visible: drawer.session.searchQuery.length > 0
            text: results.count >= 500 ? qsTr("More than 500 results")
                                       : qsTr("%n result(s)", "", results.count)
            color: drawer.mutedInk
            font.pointSize: Theme.fontSize * 0.88
        }

        ListView {
            id: results
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: drawer.session.searchResults
            ScrollBar.vertical: ScrollBar {}
            section.property: "chapter"
            section.delegate: Label {
                required property string section
                width: results.width
                text: section
                leftPadding: 18
                topPadding: 12
                bottomPadding: 4
                color: drawer.mutedInk
                font.pointSize: Theme.fontSize * 0.8
                font.weight: Font.Bold
                font.capitalization: Font.AllUppercase
                elide: Text.ElideRight
            }
            delegate: ItemDelegate {
                id: hit
                required property var modelData
                width: results.width
                leftPadding: 18
                rightPadding: 18
                background: Rectangle {
                    color: hit.hovered ? Qt.rgba(drawer.inkColor.r, drawer.inkColor.g, drawer.inkColor.b, 0.06) : "transparent"
                }
                onClicked: {
                    drawer.session.goToLocation(modelData.spine, modelData.start)
                    drawer.close()
                }
                contentItem: Label {
                    text: drawer.escapeHtml(hit.modelData.before)
                          + "<b><font color=\"" + Kirigami.Theme.highlightColor + "\">" + drawer.escapeHtml(hit.modelData.match) + "</font></b>"
                          + drawer.escapeHtml(hit.modelData.after)
                    textFormat: Text.StyledText
                    color: drawer.inkColor
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
            }
        }

        Kirigami.PlaceholderMessage {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.gridUnit
            Layout.bottomMargin: Kirigami.Units.gridUnit * 4
            visible: drawer.session.searchQuery.length > 0 && results.count === 0
            icon.source: Theme.icon("search")
            text: qsTr("No matches")
            explanation: qsTr("Try a different word. Accents are optional: “tieng viet” finds “tiếng Việt”.")
        }
    }
}
