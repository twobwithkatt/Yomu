import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Grid of all books with search, filter and sort.
Item {
    id: page
    property string filter: "all"
    signal openBook(string key)
    signal importBooks()
    signal showSettings()

    readonly property var titles: ({
        "all": qsTr("Library"),
        "reading": qsTr("In Progress"),
        "unread": qsTr("Want to Read"),
        "finished": qsTr("Finished"),
        "downloaded": qsTr("On This Device")
    })

    LibraryProxyModel {
        id: proxy
        sourceModel: App.library.model
        filter: page.filter
        search: searchField.text
        sortMode: App.settings.librarySort
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---- Toolbar ----
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageMargin
            Layout.rightMargin: Theme.pageMargin - 8
            Layout.topMargin: 26
            Layout.bottomMargin: 12
            spacing: 8

            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Label {
                    text: page.titles[page.filter] || qsTr("Library")
                    color: Theme.text
                    font.pointSize: Theme.fontSize * 2.4
                    font.weight: Font.Bold
                }
                Label {
                    text: qsTr("%n book(s)", "", proxy.count)
                    color: Theme.secondaryText
                }
            }

            Item { Layout.fillWidth: true }

            SearchField {
                id: searchField
                Layout.preferredWidth: Math.min(280, page.width * 0.3)
                placeholderText: qsTr("Search title or author")
            }

            IconButton {
                id: sortButton
                iconName: "sort"
                tip: qsTr("Sort")
                onClicked: sortMenu.popup(sortButton, 0, sortButton.height + 4)
                Menu {
                    id: sortMenu
                    Repeater {
                        model: [
                            { value: "recent", label: qsTr("Recently Read") },
                            { value: "added", label: qsTr("Recently Added") },
                            { value: "title", label: qsTr("Title") },
                            { value: "author", label: qsTr("Author") },
                            { value: "progress", label: qsTr("Progress") }
                        ]
                        MenuItem {
                            required property var modelData
                            text: modelData.label
                            checkable: true
                            checked: App.settings.librarySort === modelData.value
                            onTriggered: App.settings.librarySort = modelData.value
                        }
                    }
                }
            }

            IconButton {
                iconName: "sync"
                tip: qsTr("Refresh from Google Drive")
                visible: App.auth.signedIn && App.settings.driveFolderId.length > 0
                enabled: !App.library.refreshing
                onClicked: {
                    App.library.refreshDrive()
                    App.sync.syncNow()
                }
                RotationAnimation on rotation {
                    running: App.library.refreshing
                    from: 0; to: 360; duration: 1000; loops: Animation.Infinite
                    onStopped: parent.rotation = 0
                }
            }

            IconButton {
                iconName: "plus"
                tip: qsTr("Import EPUB files")
                onClicked: page.importBooks()
            }
        }

        // ---- Grid ----
        GridView {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: proxy
            boundsBehavior: Flickable.StopAtBounds
            cacheBuffer: 800
            leftMargin: Theme.pageMargin - 10
            rightMargin: 10
            topMargin: 12
            bottomMargin: 40
            focus: true
            keyNavigationEnabled: true

            readonly property real available: width - leftMargin - rightMargin
            readonly property int columns: Math.max(2, Math.floor(available / 190))
            readonly property real coverWidth: Math.min(170, cellWidth - 36)
            cellWidth: Math.floor(available / columns)
            cellHeight: coverWidth * 1.5 + 110

            ScrollBar.vertical: ScrollBar {}

            delegate: Item {
                id: cell
                required property int index
                required property string key
                required property string title
                required property string author
                required property url coverUrl
                required property real percent
                required property string status
                required property bool downloaded
                required property bool downloading
                required property real downloadProgress
                required property string source
                width: grid.cellWidth
                height: grid.cellHeight

                BookCard {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 10
                    coverWidth: grid.coverWidth
                    key: cell.key
                    title: cell.title
                    author: cell.author
                    coverUrl: cell.coverUrl
                    percent: cell.percent
                    status: cell.status
                    downloaded: cell.downloaded
                    downloading: cell.downloading
                    downloadProgress: cell.downloadProgress
                    source: cell.source
                    onOpen: page.openBook(cell.key)
                    onContextMenuRequested: (x, y) => bookMenu.popupFor(this, cell.key, x, y)
                }
            }

            add: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.animationNormal } }
            displaced: Transition { NumberAnimation { properties: "x,y"; duration: Theme.animationNormal; easing.type: Easing.OutCubic } }
        }
    }

    // ---- Empty states ----
    EmptyState {
        anchors.centerIn: parent
        visible: proxy.count === 0 && searchField.text.length > 0
        iconName: "search"
        title: qsTr("No results")
        text: qsTr("No books match “%1”.").arg(searchField.text)
    }

    EmptyState {
        anchors.centerIn: parent
        visible: proxy.count === 0 && searchField.text.length === 0
        iconName: page.filter === "finished" ? "check-circle" : "library"
        title: App.library.model.count === 0 ? qsTr("No books yet") : qsTr("Nothing here")
        text: App.library.model.count === 0
              ? qsTr("Connect a Google Drive folder or drop EPUB files here.")
              : qsTr("Books will appear here as you read them.")
        PillButton {
            visible: App.library.model.count === 0
            text: qsTr("Set Up Google Drive")
            iconName: "drive"
            onClicked: page.showSettings()
        }
        PillButton {
            visible: App.library.model.count === 0
            kind: "plain"
            text: qsTr("Import EPUB Files…")
            onClicked: page.importBooks()
        }
    }

    BookMenu { id: bookMenu; onOpenBook: (key) => page.openBook(key) }
}
