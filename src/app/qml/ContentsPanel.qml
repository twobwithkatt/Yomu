import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu
import Yomu.Core

// Left drawer: table of contents, bookmarks and highlights.
Drawer {
    id: drawer
    property ReaderSession session
    property color pageColor
    property color inkColor
    property color mutedInk
    property bool darkPage
    width: Math.min(380, parent.width * 0.85)
    height: parent.height
    edge: Qt.LeftEdge
    modal: true
    // Native controls inside follow the reading theme.
    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.backgroundColor: drawer.panelColor
    Kirigami.Theme.alternateBackgroundColor: Qt.tint(drawer.panelColor, Qt.rgba(drawer.inkColor.r, drawer.inkColor.g, drawer.inkColor.b, 0.06))
    Kirigami.Theme.textColor: drawer.inkColor
    Kirigami.Theme.disabledTextColor: Qt.rgba(drawer.inkColor.r, drawer.inkColor.g, drawer.inkColor.b, 0.6)
    dim: true
    padding: 0

    readonly property color panelColor: darkPage ? Qt.lighter(pageColor, 1.25) : Qt.darker(pageColor, 1.025)
    readonly property color rowHover: darkPage ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.045)
    readonly property color rowSelected: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.16)

    background: Rectangle { color: drawer.panelColor }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.3) }

    onOpened: {
        if (tabs.currentIndex === 0 && drawer.session.currentTocIndex >= 0)
            tocList.positionViewAtIndex(drawer.session.currentTocIndex, ListView.Center)
    }

    function goAndClose(fn) {
        fn()
        drawer.close()
    }

    contentItem: ColumnLayout {
        spacing: 0

        // Book header
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 20
            spacing: 14
            BookCover {
                Layout.preferredWidth: 58
                Layout.preferredHeight: 87
                property var info: App.library.model.getByKey(drawer.session.bookKey)
                source: info.coverUrl || ""
                title: drawer.session.title
                author: drawer.session.author
                elevation: 0.3
                radius: 3
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Label {
                    Layout.fillWidth: true
                    text: drawer.session.title
                    color: drawer.inkColor
                    font.weight: Font.Bold
                    font.pointSize: Theme.fontSize * 1.1
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: drawer.session.author
                    color: drawer.mutedInk
                    elide: Text.ElideRight
                }
                Label {
                    text: qsTr("%1% complete").arg(Math.round(drawer.session.percent * 100))
                    color: drawer.mutedInk
                    font.pointSize: Theme.fontSize * 0.85
                }
            }
        }

        TabBar {
            id: tabs
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            background: Item {}
            Repeater {
                model: [qsTr("Contents"), qsTr("Bookmarks"), qsTr("Highlights")]
                TabButton {
                    required property string modelData
                    required property int index
                    text: modelData
                    contentItem: Label {
                        text: parent.text
                        horizontalAlignment: Text.AlignHCenter
                        color: tabs.currentIndex === index ? Kirigami.Theme.highlightColor : drawer.mutedInk
                        font.weight: tabs.currentIndex === index ? Font.Bold : Font.Normal
                    }
                    background: Rectangle {
                        color: "transparent"
                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: parent.width * 0.6
                            height: 2
                            radius: 1
                            color: Kirigami.Theme.highlightColor
                            visible: tabs.currentIndex === index
                        }
                    }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: drawer.darkPage ? Qt.rgba(1,1,1,0.08) : Qt.rgba(0,0,0,0.07) }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            // ---- Contents ----
            ListView {
                id: tocList
                clip: true
                model: drawer.session.toc
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: tocList.width
                    leftPadding: 22 + modelData.depth * 18
                    rightPadding: 18
                    enabled: modelData.spine >= 0
                    onClicked: drawer.goAndClose(() => drawer.session.goToToc(index))
                    background: Rectangle {
                        color: index === drawer.session.currentTocIndex ? drawer.rowSelected
                             : (parent.hovered ? drawer.rowHover : "transparent")
                    }
                    contentItem: RowLayout {
                        Label {
                            Layout.fillWidth: true
                            text: modelData.title || qsTr("Section %1").arg(index + 1)
                            color: index === drawer.session.currentTocIndex ? Kirigami.Theme.highlightColor : drawer.inkColor
                            font.weight: modelData.depth === 0 ? Font.DemiBold : Font.Normal
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        Label {
                            text: modelData.spine >= 0 ? Math.round(drawer.session.fractionOfSpine(modelData.spine) * 100) + "%" : ""
                            color: drawer.mutedInk
                            font.pointSize: Theme.fontSize * 0.8
                        }
                    }
                }
            }

            // ---- Bookmarks ----
            Item {
                ListView {
                    id: bookmarkList
                    anchors.fill: parent
                    clip: true
                    model: drawer.session.bookmarks
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ItemDelegate {
                        id: bmItem
                        required property var modelData
                        width: bookmarkList.width
                        leftPadding: 20
                        rightPadding: 8
                        onClicked: drawer.goAndClose(() => drawer.session.goToBookmark(modelData.id))
                        background: Rectangle { color: bmItem.hovered ? drawer.rowHover : "transparent" }
                        contentItem: RowLayout {
                            spacing: 12
                            Icon { name: "bookmark-filled"; size: 18; color: "#E4473B" }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    Layout.fillWidth: true
                                    text: bmItem.modelData.chapter || qsTr("Bookmark")
                                    color: drawer.inkColor
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: bmItem.modelData.label
                                    color: drawer.mutedInk
                                    font.pointSize: Theme.fontSize * 0.9
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                                Label {
                                    text: Math.round(bmItem.modelData.percent * 100) + "% · " + App.formatRelativeTime(bmItem.modelData.createdAt)
                                    color: drawer.mutedInk
                                    font.pointSize: Theme.fontSize * 0.8
                                }
                            }
                            IconButton {
                                iconName: "trash"
                                iconSize: 16
                                iconColor: drawer.mutedInk
                                tip: qsTr("Delete bookmark")
                                onClicked: drawer.session.removeBookmark(bmItem.modelData.id)
                            }
                        }
                    }
                }
                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 2
                    visible: bookmarkList.count === 0
                    icon.source: Theme.icon("bookmark")
                    text: qsTr("No bookmarks")
                    explanation: qsTr("Press Ctrl+D or the bookmark button to mark a page.")
                }
            }

            // ---- Highlights ----
            Item {
                ListView {
                    id: hlList
                    anchors.fill: parent
                    clip: true
                    model: drawer.session.highlights
                    spacing: 2
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ItemDelegate {
                        id: hlItem
                        required property var modelData
                        width: hlList.width
                        leftPadding: 20
                        rightPadding: 8
                        onClicked: drawer.goAndClose(() => drawer.session.goToHighlight(modelData.id))
                        background: Rectangle { color: hlItem.hovered ? drawer.rowHover : "transparent" }
                        contentItem: RowLayout {
                            spacing: 12
                            Rectangle {
                                Layout.preferredWidth: 4
                                Layout.fillHeight: true
                                radius: 2
                                color: Theme.highlightColors[hlItem.modelData.color] || Theme.highlightColors.yellow
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Label {
                                    Layout.fillWidth: true
                                    text: "“" + hlItem.modelData.text + "”"
                                    color: drawer.inkColor
                                    font.family: Theme.serifFamily
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 4
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    visible: hlItem.modelData.note.length > 0
                                    text: hlItem.modelData.note
                                    color: drawer.inkColor
                                    font.italic: true
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 3
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: (hlItem.modelData.chapter ? hlItem.modelData.chapter + " · " : "") + Math.round(hlItem.modelData.percent * 100) + "%"
                                    color: drawer.mutedInk
                                    font.pointSize: Theme.fontSize * 0.8
                                    elide: Text.ElideRight
                                }
                            }
                            IconButton {
                                iconName: "copy"
                                iconSize: 15
                                iconColor: drawer.mutedInk
                                tip: qsTr("Copy")
                                onClicked: App.copyText(hlItem.modelData.text)
                            }
                            IconButton {
                                iconName: "trash"
                                iconSize: 15
                                iconColor: drawer.mutedInk
                                tip: qsTr("Delete highlight")
                                onClicked: drawer.session.removeHighlight(hlItem.modelData.id)
                            }
                        }
                    }
                }
                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 2
                    visible: hlList.count === 0
                    icon.source: Theme.icon("highlighter")
                    text: qsTr("No highlights")
                    explanation: qsTr("Select text in the book to highlight it or add a note.")
                }
            }
        }
    }
}
