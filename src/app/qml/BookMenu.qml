import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// Context menu for a book.
QQC2.Menu {
    id: menu
    property string bookKey
    property var info: ({})

    function popupFor(item, key, x, y) {
        bookKey = key
        info = App.library.model.getByKey(key)
        popup(item, x, y)
    }

    QQC2.MenuItem {
        text: menu.info.downloaded ? qsTr("Open") : qsTr("Download and Open")
        icon.name: "document-open"
        icon.color: Kirigami.Theme.textColor
        onTriggered: applicationWindow().openBook(menu.bookKey)
    }
    QQC2.MenuItem {
        text: qsTr("Download")
        icon.name: "download"
        icon.color: Kirigami.Theme.textColor
        visible: menu.info.downloaded !== true && menu.info.source === "drive"
        height: visible ? implicitHeight : 0
        onTriggered: App.library.download(menu.bookKey)
    }
    QQC2.MenuSeparator {}
    QQC2.MenuItem {
        text: menu.info.status === "finished" ? qsTr("Mark as Unfinished") : qsTr("Mark as Finished")
        icon.name: "emblem-checked"
        icon.color: Kirigami.Theme.textColor
        onTriggered: App.library.setFinished(menu.bookKey, menu.info.status !== "finished")
    }
    QQC2.MenuSeparator {}
    QQC2.MenuItem {
        text: qsTr("Remove Download")
        icon.name: "edit-delete"
        icon.color: Kirigami.Theme.textColor
        visible: menu.info.downloaded === true && menu.info.source === "drive"
        height: visible ? implicitHeight : 0
        onTriggered: App.library.removeDownload(menu.bookKey)
    }
    QQC2.MenuItem {
        text: qsTr("Remove from Library")
        icon.name: "edit-delete"
        icon.color: Kirigami.Theme.textColor
        visible: menu.info.source === "local"
        height: visible ? implicitHeight : 0
        onTriggered: confirmRemove.open()
    }

    Kirigami.PromptDialog {
        id: confirmRemove
        parent: QQC2.Overlay.overlay
        title: qsTr("Remove “%1”?").arg(menu.info.title || "")
        subtitle: qsTr("The book file is deleted from this computer. Bookmarks and highlights that were synced stay in your Google Drive.")
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        onAccepted: App.library.removeBook(menu.bookKey)
    }
}
