import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// Floating toolbar for a text selection or an existing highlight.
Popup {
    id: menu
    property ReaderSession session
    property Item viewItem
    property string highlightId: ""
    property string currentColor: ""
    property bool keepSelection: false   // the note dialog still needs the selection
    signal editNote(string id)
    signal noteForSelection()
    signal searchText(string text)

    padding: 6
    modal: false
    focus: false
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: 14
        color: Theme.dark ? "#3A3A3C" : "#FFFFFF"
        border.width: 1
        border.color: Theme.withAlpha(Kirigami.Theme.textColor, 0.12)
    }

    onClosed: {
        if (highlightId === "" && !keepSelection)
            session.clearSelection()
        highlightId = ""
        keepSelection = false
    }

    function placeAt(x, y, w, h) {
        const pw = implicitWidth
        const ph = implicitHeight
        let px = x + w / 2 - pw / 2
        px = Math.max(8, Math.min(px, viewItem.width - pw - 8))
        let py = y - ph - 10
        if (py < 60)
            py = y + h + 10
        menu.x = px
        menu.y = py
    }

    function showForSelection() {
        highlightId = ""
        currentColor = ""
        const s = session.selection
        placeAt(s.x, s.y, s.width, s.height)
        open()
    }

    function showForHighlight(id, x, y, w, h) {
        const hl = session.highlight(id)
        highlightId = id
        currentColor = hl.color || ""
        placeAt(x, y, w, h)
        open()
    }

    component ToolButtonText: AbstractButton {
        id: tb
        property string iconName
        implicitHeight: 34
        implicitWidth: tbRow.implicitWidth + 18
        hoverEnabled: true
        background: Rectangle { radius: 9; color: tb.down ? Theme.withAlpha(Kirigami.Theme.textColor, 0.13) : (tb.hovered ? Theme.withAlpha(Kirigami.Theme.textColor, 0.07) : "transparent") }
        contentItem: Item {
            RowLayout {
                id: tbRow
                anchors.centerIn: parent
                spacing: 6
                Icon { name: tb.iconName; size: 16; color: tb.iconName === "trash" ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor }
                Label { text: tb.text; color: tb.iconName === "trash" ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor }
            }
        }
    }

    contentItem: RowLayout {
        spacing: 4

        Repeater {
            model: Theme.highlightOrder
            delegate: AbstractButton {
                id: dot
                required property string modelData
                implicitWidth: 34
                implicitHeight: 34
                hoverEnabled: true
                Accessible.name: modelData
                onClicked: {
                    if (menu.highlightId !== "") {
                        const hl = menu.session.highlight(menu.highlightId)
                        menu.session.updateHighlight(menu.highlightId, modelData, hl.note || "")
                    } else {
                        menu.session.highlightSelection(modelData)
                    }
                    menu.close()
                }
                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: dot.hovered ? 24 : 22
                        height: width
                        radius: width / 2
                        color: Theme.highlightColors[dot.modelData]
                        border.width: menu.currentColor === dot.modelData ? 3 : 0
                        border.color: Theme.dark ? "white" : "#1D1D1F"
                        Behavior on width { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                    }
                }
            }
        }

        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.withAlpha(Kirigami.Theme.textColor, 0.12) }

        ToolButtonText {
            iconName: "note"
            text: qsTr("Note")
            onClicked: {
                if (menu.highlightId !== "") {
                    menu.editNote(menu.highlightId)
                } else {
                    menu.keepSelection = true
                    menu.noteForSelection()
                }
                menu.close()
            }
        }
        ToolButtonText {
            iconName: "copy"
            text: qsTr("Copy")
            onClicked: {
                const t = menu.highlightId !== "" ? menu.session.highlight(menu.highlightId).text : menu.session.selection.text
                App.copyText(t)
                menu.close()
            }
        }
        ToolButtonText {
            visible: menu.highlightId === ""
            iconName: "search"
            text: qsTr("Search")
            onClicked: {
                const t = menu.session.selection.text
                menu.close()
                menu.searchText(t)
            }
        }
        ToolButtonText {
            visible: menu.highlightId !== ""
            iconName: "trash"
            text: qsTr("Delete")
            onClicked: {
                menu.session.removeHighlight(menu.highlightId)
                menu.close()
            }
        }
    }
}
