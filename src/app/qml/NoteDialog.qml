import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// Add or edit the note attached to a highlight.
Kirigami.Dialog {
    id: dialog
    property ReaderSession session
    property string highlightId: ""
    property string quote: ""
    property string color: "yellow"

    parent: QQC2.Overlay.overlay
    title: highlightId !== "" ? qsTr("Edit Note") : qsTr("Add Note")
    preferredWidth: Kirigami.Units.gridUnit * 26
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Save | Kirigami.Dialog.Cancel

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

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Rectangle {
                Layout.preferredWidth: 4
                Layout.fillHeight: true
                radius: 2
                color: Theme.highlightColors[dialog.color] || Theme.highlightColors.yellow
            }
            QQC2.Label {
                Layout.fillWidth: true
                text: dialog.quote
                font.family: Theme.serifFamily
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.Wrap
                maximumLineCount: 4
                elide: Text.ElideRight
            }
        }
        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 8
            QQC2.TextArea {
                id: noteArea
                placeholderText: qsTr("Write your thoughts…")
                wrapMode: TextEdit.Wrap
            }
        }
    }
}
