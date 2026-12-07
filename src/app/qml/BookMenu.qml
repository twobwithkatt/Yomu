import QtQuick
import QtQuick.Controls
import Yomu
import Yomu.Core

// Context menu for a book.
Menu {
    id: menu
    property string bookKey
    property var info: ({})
    signal openBook(string key)

    function popupFor(item, key, x, y) {
        bookKey = key
        info = App.library.model.getByKey(key)
        popup(item, x, y)
    }

    MenuItem {
        text: menu.info.downloaded ? qsTr("Open") : qsTr("Download and Open")
        onTriggered: menu.openBook(menu.bookKey)
    }
    MenuItem {
        text: qsTr("Download")
        visible: !menu.info.downloaded && menu.info.source === "drive" ? true : false
        height: visible ? implicitHeight : 0
        onTriggered: App.library.download(menu.bookKey)
    }
    MenuSeparator {}
    MenuItem {
        text: menu.info.status === "finished" ? qsTr("Mark as Unfinished") : qsTr("Mark as Finished")
        onTriggered: App.library.setFinished(menu.bookKey, menu.info.status !== "finished")
    }
    MenuSeparator {}
    MenuItem {
        text: qsTr("Remove Download")
        visible: menu.info.downloaded && menu.info.source === "drive" ? true : false
        height: visible ? implicitHeight : 0
        onTriggered: App.library.removeDownload(menu.bookKey)
    }
    MenuItem {
        text: qsTr("Remove from Library")
        visible: menu.info.source === "local" ? true : false
        height: visible ? implicitHeight : 0
        onTriggered: confirmRemove.open()
    }

    Dialog {
        id: confirmRemove
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("Remove “%1”?").arg(menu.info.title || "")
        standardButtons: Dialog.Cancel | Dialog.Ok
        Label {
            text: qsTr("The book file is deleted from this computer. Bookmarks and highlights that were synced stay in your Google Drive.")
            wrapMode: Text.Wrap
            width: 360
            color: Theme.secondaryText
        }
        onAccepted: App.library.removeBook(menu.bookKey)
    }
}
