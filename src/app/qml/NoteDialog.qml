import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Add or edit the note attached to a highlight.
Dialog {
    id: dialog
    property ReaderSession session
    property string highlightId: ""
    property string quote: ""
    property string color: "yellow"
    property var pendingSelection: null

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(480, parent.width - 48)
    modal: true
    padding: 20
    title: highlightId !== "" ? qsTr("Edit Note") : qsTr("Add Note")

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.elevated
        border.width: Theme.dark ? 1 : 0
        border.color: Theme.separator
    }
    header: Label {
        text: dialog.title
        padding: 20
        bottomPadding: 0
        font.pointSize: Theme.fontSize * 1.3
        font.weight: Font.Bold
        color: Theme.text
    }

    function edit(id) {
        const hl = session.highlight(id)
        highlightId = id
        quote = hl.text || ""
        color = hl.color || "yellow"
        noteArea.text = hl.note || ""
        open()
    }

    function createFromSelection() {
        highlightId = ""
        quote = session.selection.text || ""
        color = "yellow"
        noteArea.text = ""
        open()
    }

    onOpened: noteArea.forceActiveFocus()

    onAccepted: {
        if (highlightId !== "")
            session.updateHighlight(highlightId, color, noteArea.text.trim())
        else
            session.highlightSelection(color, noteArea.text.trim())
    }
    onRejected: if (highlightId === "") session.clearSelection()

    contentItem: ColumnLayout {
        spacing: 14
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Rectangle {
                Layout.preferredWidth: 4
                Layout.fillHeight: true
                radius: 2
                color: Theme.highlightColors[dialog.color] || Theme.highlightColors.yellow
            }
            Label {
                Layout.fillWidth: true
                text: dialog.quote
                font.family: Theme.serifFamily
                color: Theme.secondaryText
                wrapMode: Text.Wrap
                maximumLineCount: 4
                elide: Text.ElideRight
            }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 140
            TextArea {
                id: noteArea
                placeholderText: qsTr("Write your thoughts…")
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                color: Theme.text
                background: Rectangle {
                    radius: 10
                    color: Theme.surfaceAlt
                    border.width: noteArea.activeFocus ? 2 : 0
                    border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.5)
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            PillButton { kind: "plain"; text: qsTr("Cancel"); onClicked: dialog.reject() }
            PillButton { text: qsTr("Save"); onClicked: dialog.accept() }
        }
    }
}
