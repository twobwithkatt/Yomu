import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Dialogs
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

Kirigami.ApplicationWindow {
    id: root
    width: Kirigami.Units.gridUnit * 72
    height: Kirigami.Units.gridUnit * 46
    minimumWidth: Kirigami.Units.gridUnit * 30
    minimumHeight: Kirigami.Units.gridUnit * 24
    title: readerOpen && pageStack.layers.currentItem.bookTitle
           ? pageStack.layers.currentItem.bookTitle + " — Yomu" : "Yomu"

    readonly property bool readerOpen: pageStack.layers.depth > 1
    property string section: ""
    property string pendingOpenKey

    pageStack.globalToolBar.preferredHeight: Kirigami.Units.gridUnit * 3
    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.ToolBar
    pageStack.globalToolBar.showNavigationButtons: Kirigami.ApplicationHeaderStyle.NoNavigationButtons
    pageStack.columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn

    globalDrawer: Sidebar {
        window: root
        current: root.section
        enabled: !root.readerOpen
        onSelected: (id) => root.showSection(id)
    }

    // ---- Navigation ------------------------------------------------------------
    Component { id: readingNowComponent; ReadingNowPage {} }
    Component { id: libraryComponent; LibraryPage {} }
    Component { id: settingsComponent; SettingsPage {} }
    Component {
        id: readerComponent
        ReaderPage { onCloseRequested: root.pageStack.layers.pop() }
    }

    function showSection(id) {
        if (id === section && pageStack.depth > 0)
            return
        section = id
        pageStack.clear()
        if (id === "home")
            pageStack.push(readingNowComponent)
        else if (id === "settings")
            pageStack.push(settingsComponent)
        else
            pageStack.push(libraryComponent, { filter: id })
    }

    function openBook(key) {
        const info = App.library.model.getByKey(key)
        if (!info.key)
            return
        if (!info.downloaded) {
            pendingOpenKey = key
            App.library.download(key)
            showPassiveNotification(qsTr("Downloading “%1”…").arg(info.title))
            return
        }
        pageStack.layers.push(readerComponent, { bookKey: key })
    }

    function importBooks() { importDialog.open() }

    Component.onCompleted: showSection(App.debug.section || "home")

    Connections {
        target: App.library
        function onBookDownloaded(key) {
            if (key === root.pendingOpenKey) {
                root.pendingOpenKey = ""
                if (!root.readerOpen)
                    root.openBook(key)
            }
        }
        // Imports arrive one by one; announce them together.
        function onBookImported(key, title) {
            importBatch.titles.push(title)
            importBatch.restart()
        }
    }

    Timer {
        id: importBatch
        property var titles: []
        interval: 250
        onTriggered: {
            if (titles.length === 1)
                root.showPassiveNotification(qsTr("Added “%1”").arg(titles[0]))
            else if (titles.length > 1)
                root.showPassiveNotification(qsTr("Added %n book(s)", "", titles.length))
            titles = []
        }
    }

    Connections {
        target: App
        function onNotify(message, isError) { root.showPassiveNotification(message, isError ? "long" : "short") }
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import EPUB files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("EPUB books (*.epub)")]
        onAccepted: App.library.importUrls(selectedFiles)
    }

    // Drag & drop .epub files anywhere on the window.
    DropArea {
        parent: root.contentItem
        anchors.fill: parent
        keys: ["text/uri-list"]
        enabled: !root.readerOpen
        onEntered: (drag) => dropHint.visible = drag.hasUrls
        onExited: dropHint.visible = false
        onDropped: (drop) => {
            dropHint.visible = false
            if (drop.hasUrls)
                App.library.importUrls(drop.urls)
        }
    }

    Rectangle {
        id: dropHint
        parent: root.contentItem
        visible: false
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing
        radius: Kirigami.Units.cornerRadius * 2
        color: Theme.withAlpha(Kirigami.Theme.highlightColor, 0.12)
        border.width: 2
        border.color: Kirigami.Theme.highlightColor
        z: 900
        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            icon.name: "document-import"
            text: qsTr("Drop EPUB files to add them to your library")
        }
    }

    // Screenshot / debugging helper (YOMU_DEBUG_OPEN).
    Timer {
        interval: 400
        running: App.debug.openIndex >= 0
        onTriggered: {
            const key = App.library.model.get(App.debug.openIndex).key
            if (key)
                root.openBook(key)
        }
    }

    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "F11"
        onActivated: root.visibility = root.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
    }
    Shortcut {
        sequences: [StandardKey.Open]
        enabled: !root.readerOpen
        onActivated: root.importBooks()
    }
}
