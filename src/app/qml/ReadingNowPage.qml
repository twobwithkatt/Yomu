import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// "Reading Now": hero card for the current book + shelves.
Item {
    id: page
    signal openBook(string key)
    signal importBooks()
    signal showLibrary()
    signal showSettings()

    LibraryProxyModel { id: inProgress; sourceModel: App.library.model; filter: "reading"; sortMode: "recent" }
    LibraryProxyModel { id: recentlyAdded; sourceModel: App.library.model; sortMode: "added" }
    LibraryProxyModel { id: unread; sourceModel: App.library.model; filter: "unread"; sortMode: "added" }

    property var current: null
    function refreshCurrent() { current = inProgress.count > 0 ? inProgress.get(0) : null }
    Component.onCompleted: refreshCurrent()
    Connections {
        target: inProgress
        function onCountChanged() { page.refreshCurrent() }
        function onLayoutChanged() { page.refreshCurrent() }
        function onDataChanged() { page.refreshCurrent() }
        function onModelReset() { page.refreshCurrent() }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: Theme.pageMargin
            y: 28
            width: flick.width - 2 * Theme.pageMargin
            spacing: 30

            // ---- Header ----
            ColumnLayout {
                spacing: 2
                Label {
                    text: new Date().toLocaleDateString(Qt.locale(App.language === "vi" ? "vi_VN" : "en_US"), "dddd, d MMMM").toUpperCase()
                    color: Theme.secondaryText
                    font.pointSize: Theme.fontSize * 0.85
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.4
                }
                Label {
                    text: qsTr("Reading Now")
                    color: Theme.text
                    font.pointSize: Theme.fontSize * 2.4
                    font.weight: Font.Bold
                }
            }

            // ---- Empty library ----
            EmptyState {
                visible: App.library.model.count === 0
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 60
                iconName: "book-open"
                title: qsTr("Your library is empty")
                text: App.auth.signedIn
                      ? qsTr("Choose the Google Drive folder that holds your EPUB books, or import files from this computer.")
                      : qsTr("Connect Google Drive to read the EPUB books in a shared folder and sync your progress, or import files from this computer.")
                PillButton {
                    text: App.auth.signedIn ? qsTr("Choose Drive Folder") : qsTr("Connect Google Drive")
                    iconName: "drive"
                    onClicked: page.showSettings()
                }
                PillButton {
                    kind: "plain"
                    text: qsTr("Import EPUB Files…")
                    iconName: "import"
                    onClicked: page.importBooks()
                }
            }

            // ---- Continue reading hero ----
            Rectangle {
                id: hero
                visible: page.current !== null
                Layout.fillWidth: true
                implicitHeight: heroRow.implicitHeight + 56
                radius: Theme.radiusLarge + 4
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Theme.dark ? "#2E2A26" : "#FFF4E6" }
                    GradientStop { position: 1; color: Theme.surface }
                }
                border.width: Theme.dark ? 0 : 1
                border.color: Theme.separator

                RowLayout {
                    id: heroRow
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 32

                    BookCover {
                        Layout.preferredWidth: 150
                        Layout.preferredHeight: 225
                        source: page.current ? page.current.coverUrl : ""
                        title: page.current ? page.current.title : ""
                        author: page.current ? page.current.author : ""
                        elevation: heroHover.hovered ? 1 : 0.6
                        Behavior on elevation { NumberAnimation { duration: Theme.animationNormal } }
                        HoverHandler { id: heroHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: page.openBook(page.current.key) }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 6
                        Label {
                            text: qsTr("CONTINUE READING")
                            color: Theme.accent
                            font.pointSize: Theme.fontSize * 0.82
                            font.weight: Font.Bold
                            font.letterSpacing: 0.8
                        }
                        Label {
                            Layout.fillWidth: true
                            text: page.current ? page.current.title : ""
                            color: Theme.text
                            font.family: Theme.serifFamily
                            font.pointSize: Theme.fontSize * 2
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.fillWidth: true
                            text: page.current ? page.current.author : ""
                            color: Theme.secondaryText
                            font.pointSize: Theme.fontSize * 1.1
                            elide: Text.ElideRight
                        }
                        RowLayout {
                            Layout.topMargin: 14
                            Layout.maximumWidth: 420
                            spacing: 12
                            Rectangle {
                                Layout.fillWidth: true
                                height: 5
                                radius: 2.5
                                color: Theme.separator
                                Rectangle {
                                    width: parent.width * (page.current ? page.current.percent : 0)
                                    height: parent.height
                                    radius: 2.5
                                    color: Theme.accent
                                    Behavior on width { NumberAnimation { duration: Theme.animationNormal } }
                                }
                            }
                            Label {
                                text: page.current ? qsTr("%1% read").arg(Math.round(page.current.percent * 100)) : ""
                                color: Theme.secondaryText
                                font.pointSize: Theme.fontSize * 0.9
                            }
                        }
                        RowLayout {
                            Layout.topMargin: 16
                            spacing: 10
                            PillButton {
                                text: qsTr("Continue Reading")
                                iconName: "book-open"
                                onClicked: page.openBook(page.current.key)
                            }
                            PillButton {
                                kind: "plain"
                                visible: page.current && !page.current.downloaded
                                text: qsTr("Download")
                                iconName: "cloud-download"
                                onClicked: App.library.download(page.current.key)
                            }
                        }
                    }
                }
            }

            // ---- Shelves ----
            Shelf {
                Layout.fillWidth: true
                visible: inProgress.count > 1
                title: qsTr("In Progress")
                model: inProgress
                onOpenBook: (key) => page.openBook(key)
            }

            Shelf {
                Layout.fillWidth: true
                visible: unread.count > 0
                title: page.current ? qsTr("Up Next") : qsTr("Start Reading")
                model: unread
                onOpenBook: (key) => page.openBook(key)
                onSeeAll: page.showLibrary()
            }

            Shelf {
                Layout.fillWidth: true
                visible: recentlyAdded.count > 0
                title: qsTr("Recently Added")
                model: recentlyAdded
                onOpenBook: (key) => page.openBook(key)
                onSeeAll: page.showLibrary()
            }
        }
    }
}
