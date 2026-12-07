import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// "Reading Now": continue card for the current book + shelves.
Kirigami.ScrollablePage {
    id: page
    title: qsTr("Reading Now")
    padding: Kirigami.Units.gridUnit * 1.5
    background: Rectangle { color: Theme.canvas }

    actions: [
        Kirigami.Action {
            text: qsTr("Import EPUB Files…")
            icon.name: "document-import"
            icon.color: Kirigami.Theme.textColor
            displayHint: Kirigami.DisplayHint.KeepVisible
            onTriggered: applicationWindow().importBooks()
        }
    ]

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

    LibraryEmptyState {
        parent: page
        anchors.centerIn: parent
        width: Math.min(parent.width - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 29)
        visible: App.library.model.count === 0
        iconName: "book-open"
        title: qsTr("Your library is empty")
        description: qsTr("Import an EPUB to start reading, or connect Google Drive to sync your library.")
        actions: [
            LibraryButton {
                primary: true
                iconName: "import"
                text: qsTr("Import EPUB Files…")
                onClicked: applicationWindow().importBooks()
            },
            LibraryButton {
                iconName: "drive"
                text: App.auth.signedIn ? qsTr("Choose Drive Folder") : qsTr("Connect Google Drive")
                onClicked: applicationWindow().showSection("settings")
            }
        ]
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit * 1.5
        visible: App.library.model.count > 0

        QQC2.Label {
            text: new Date().toLocaleDateString(Qt.locale(App.language === "vi" ? "vi_VN" : "en_US"), "dddd, d MMMM")
            color: Theme.secondary
        }

        // ---- Continue reading ----
        Kirigami.AbstractCard {
            id: continueCard
            visible: page.current !== null
            Layout.fillWidth: true
            padding: Kirigami.Units.largeSpacing
            onClicked: if (page.current) applicationWindow().openBook(page.current.key)
            background: Rectangle {
                radius: 16
                color: continueCard.hovered ? Theme.accentSurface : Theme.surface
                border.width: continueCard.visualFocus ? 2 : 1
                border.color: continueCard.visualFocus ? Theme.accent : Theme.divider
            }

            contentItem: GridLayout {
                columns: width < Kirigami.Units.gridUnit * 29 ? 1 : 2
                columnSpacing: Kirigami.Units.gridUnit * 1.5
                rowSpacing: Kirigami.Units.largeSpacing

                BookCover {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 8
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 12
                    Layout.margins: Kirigami.Units.largeSpacing
                    source: page.current ? page.current.coverUrl : ""
                    title: page.current ? page.current.title : ""
                    author: page.current ? page.current.author : ""
                    elevation: 0.6
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: Kirigami.Units.smallSpacing
                    QQC2.Label {
                        text: qsTr("Continue reading")
                        color: Theme.accent
                        font.weight: Font.DemiBold
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        color: Theme.ink
                        font.family: Theme.serifFamily
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.9
                        font.weight: Font.DemiBold
                        text: page.current ? page.current.title : ""
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: page.current ? page.current.author : ""
                        color: Theme.secondary
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: Kirigami.Units.largeSpacing
                        Layout.maximumWidth: Kirigami.Units.gridUnit * 24
                        spacing: Kirigami.Units.largeSpacing
                        ReadingProgress {
                            Layout.fillWidth: true
                            value: page.current ? page.current.percent : 0
                            fillColor: Theme.accent
                        }
                        QQC2.Label {
                            text: page.current ? qsTr("%1% read").arg(Math.round(page.current.percent * 100)) : ""
                            color: Theme.secondary
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: Kirigami.Units.largeSpacing
                        columns: width < Kirigami.Units.gridUnit * 21 ? 1 : 2
                        columnSpacing: Kirigami.Units.smallSpacing
                        rowSpacing: Kirigami.Units.smallSpacing
                        LibraryButton {
                            text: qsTr("Continue Reading")
                            iconName: "book-open"
                            primary: true
                            onClicked: applicationWindow().openBook(page.current.key)
                        }
                        LibraryButton {
                            visible: page.current !== null && !page.current.downloaded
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
        }
        Shelf {
            Layout.fillWidth: true
            visible: unread.count > 0
            title: page.current ? qsTr("Up Next") : qsTr("Start Reading")
            model: unread
        }
        Shelf {
            Layout.fillWidth: true
            visible: recentlyAdded.count > 0
            title: qsTr("Recently Added")
            model: recentlyAdded
        }
    }
}
