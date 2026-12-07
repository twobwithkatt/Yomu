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

    actions: [
        Kirigami.Action {
            text: qsTr("Import EPUB Files…")
            icon.source: Theme.icon("import")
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

    Kirigami.PlaceholderMessage {
        parent: page
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: App.library.model.count === 0
        icon.source: Theme.icon("book-open")
        text: qsTr("Your library is empty")
        explanation: App.auth.signedIn
                     ? qsTr("Choose the Google Drive folder that holds your EPUB books, or import files from this computer.")
                     : qsTr("Connect Google Drive to read the EPUB books in a shared folder and sync your progress, or import files from this computer.")
        helpfulAction: Kirigami.Action {
            text: App.auth.signedIn ? qsTr("Choose Drive Folder") : qsTr("Connect Google Drive")
            icon.source: Theme.icon("drive")
            onTriggered: applicationWindow().showSection("settings")
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit * 1.5
        visible: App.library.model.count > 0

        QQC2.Label {
            text: new Date().toLocaleDateString(Qt.locale(App.language === "vi" ? "vi_VN" : "en_US"), "dddd, d MMMM")
            color: Kirigami.Theme.disabledTextColor
        }

        // ---- Continue reading ----
        Kirigami.AbstractCard {
            visible: page.current !== null
            Layout.fillWidth: true
            showClickFeedback: true
            onClicked: applicationWindow().openBook(page.current.key)

            contentItem: RowLayout {
                spacing: Kirigami.Units.gridUnit * 1.5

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
                        color: Kirigami.Theme.highlightColor
                        font.weight: Font.DemiBold
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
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
                        color: Kirigami.Theme.disabledTextColor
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
                        }
                        QQC2.Label {
                            text: page.current ? qsTr("%1% read").arg(Math.round(page.current.percent * 100)) : ""
                            color: Kirigami.Theme.disabledTextColor
                        }
                    }
                    RowLayout {
                        Layout.topMargin: Kirigami.Units.largeSpacing
                        spacing: Kirigami.Units.smallSpacing
                        QQC2.Button {
                            text: qsTr("Continue Reading")
                            icon.source: Theme.icon("book-open")
                            highlighted: true
                            onClicked: applicationWindow().openBook(page.current.key)
                        }
                        QQC2.Button {
                            visible: page.current !== null && !page.current.downloaded
                            text: qsTr("Download")
                            icon.source: Theme.icon("cloud-download")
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
