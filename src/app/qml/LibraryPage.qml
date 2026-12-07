import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// Grid of books with search, filter and sort.
Kirigami.ScrollablePage {
    id: page
    property string filter: "all"

    readonly property var titles: ({
        "all": qsTr("Library"),
        "reading": qsTr("In Progress"),
        "unread": qsTr("Want to Read"),
        "finished": qsTr("Finished"),
        "downloaded": qsTr("On This Device")
    })
    title: titles[filter] || qsTr("Library")
    background: Rectangle { color: Theme.canvas }

    LibraryProxyModel {
        id: proxy
        sourceModel: App.library.model
        filter: page.filter
        search: searchField.text
        sortMode: App.settings.librarySort
    }

    header: QQC2.ToolBar {
        padding: Kirigami.Units.largeSpacing
        background: Rectangle { color: Theme.canvas }
        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing
            Kirigami.SearchField {
                id: searchField
                Layout.fillWidth: true
                Layout.maximumWidth: Kirigami.Units.gridUnit * 20
                placeholderText: qsTr("Search title or author")
                delaySearch: false
            }
            Item { Layout.fillWidth: true }
            QQC2.Label {
                text: qsTr("%n book(s)", "", proxy.count)
                color: Theme.secondary
            }
        }
    }

    actions: [
        Kirigami.Action {
            id: sortAction
            text: qsTr("Sort")
            icon.name: "view-sort-ascending"
            icon.color: Kirigami.Theme.textColor
            Kirigami.Action { text: qsTr("Recently Read"); checkable: true; checked: App.settings.librarySort === "recent"; onTriggered: App.settings.librarySort = "recent" }
            Kirigami.Action { text: qsTr("Recently Added"); checkable: true; checked: App.settings.librarySort === "added"; onTriggered: App.settings.librarySort = "added" }
            Kirigami.Action { text: qsTr("Title"); checkable: true; checked: App.settings.librarySort === "title"; onTriggered: App.settings.librarySort = "title" }
            Kirigami.Action { text: qsTr("Author"); checkable: true; checked: App.settings.librarySort === "author"; onTriggered: App.settings.librarySort = "author" }
            Kirigami.Action { text: qsTr("Progress"); checkable: true; checked: App.settings.librarySort === "progress"; onTriggered: App.settings.librarySort = "progress" }
        },
        Kirigami.Action {
            text: qsTr("Refresh from Google Drive")
            icon.name: "view-refresh"
            icon.color: Kirigami.Theme.textColor
            visible: App.auth.signedIn && App.settings.driveFolderId.length > 0
            enabled: !App.library.refreshing
            onTriggered: {
                App.library.refreshDrive()
                App.sync.syncNow()
            }
        },
        Kirigami.Action {
            text: qsTr("Import EPUB Files…")
            icon.name: "list-add"
            icon.color: Kirigami.Theme.textColor
            onTriggered: applicationWindow().importBooks()
        }
    ]

    GridView {
        id: grid
        model: proxy
        clip: true
        focus: true
        keyNavigationEnabled: true
        cacheBuffer: 800
        topMargin: Kirigami.Units.largeSpacing
        bottomMargin: Kirigami.Units.gridUnit * 2

        readonly property int columns: Math.max(2, Math.floor(width / (Kirigami.Units.gridUnit * 10.5)))
        readonly property real coverWidth: Math.min(Kirigami.Units.gridUnit * 9, cellWidth - Kirigami.Units.gridUnit * 2)
        cellWidth: Math.floor(width / columns)
        cellHeight: coverWidth * 1.5 + Kirigami.Units.gridUnit * 6

        delegate: Item {
            id: cell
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
                y: Kirigami.Units.largeSpacing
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
                onOpen: applicationWindow().openBook(cell.key)
                onContextMenuRequested: (x, y) => bookMenu.popupFor(this, cell.key, x, y)
            }
        }

        add: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration } }
        displaced: Transition { NumberAnimation { properties: "x,y"; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }

        LibraryEmptyState {
            anchors.centerIn: parent
            width: Math.min(parent.width - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 28)
            visible: proxy.count === 0
            iconName: searchField.text.length > 0 ? "search" : page.filter === "finished" ? "check-circle" : "library"
            title: searchField.text.length > 0 ? qsTr("No results")
                   : App.library.model.count === 0 ? qsTr("No books yet") : qsTr("Nothing here")
            description: searchField.text.length > 0 ? qsTr("No books match “%1”.").arg(searchField.text)
                         : App.library.model.count === 0 ? qsTr("Connect a Google Drive folder or drop EPUB files here.")
                         : qsTr("Books will appear here as you read them.")
            actions: [
                LibraryButton {
                    Layout.alignment: Qt.AlignHCenter
                    visible: App.library.model.count === 0 && !searchField.text.length
                    primary: true
                    iconName: "import"
                    text: qsTr("Import EPUB Files…")
                    onClicked: applicationWindow().importBooks()
                },
                LibraryButton {
                    Layout.alignment: Qt.AlignHCenter
                    visible: App.library.model.count === 0 && !searchField.text.length
                    iconName: "drive"
                    text: qsTr("Set Up Google Drive")
                    onClicked: applicationWindow().showSection("settings")
                }
            ]
        }
    }

    BookMenu { id: bookMenu }
}
