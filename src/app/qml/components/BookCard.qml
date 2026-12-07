import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Grid cell: cover + title + author + reading state.
Item {
    id: card
    // Filled from LibraryModel roles.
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
    property real coverWidth: 150

    signal open()
    signal contextMenuRequested(real x, real y)

    implicitWidth: coverWidth
    implicitHeight: coverWidth * 1.5 + info.implicitHeight + 14

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: card.open()
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (eventPoint) => card.contextMenuRequested(eventPoint.position.x, eventPoint.position.y)
    }
    Keys.onReturnPressed: card.open()
    Keys.onSpacePressed: card.open()
    Accessible.role: Accessible.Button
    Accessible.name: title

    Item {
        id: coverArea
        width: card.coverWidth
        height: card.coverWidth * 1.5

        BookCover {
            id: cover
            width: parent.width
            height: parent.height
            source: card.coverUrl
            title: card.title
            author: card.author
            elevation: hover.hovered ? 1.0 : 0.35
            transform: Translate { y: hover.hovered ? -4 : 0; Behavior on y { NumberAnimation { duration: Theme.animationNormal; easing.type: Easing.OutCubic } } }
            Behavior on elevation { NumberAnimation { duration: Theme.animationNormal } }
        }

        // Download overlay
        Rectangle {
            anchors.fill: parent
            radius: 5
            color: Qt.rgba(0, 0, 0, 0.45)
            visible: card.downloading
            Column {
                anchors.centerIn: parent
                spacing: 8
                BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: card.downloading }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: Math.round(card.downloadProgress * 100) + "%"
                    color: "white"
                    font.weight: Font.DemiBold
                }
            }
        }
    }

    ColumnLayout {
        id: info
        anchors.top: coverArea.bottom
        anchors.topMargin: 10
        width: card.coverWidth
        spacing: 2

        Label {
            Layout.fillWidth: true
            text: card.title
            font.weight: Font.DemiBold
            color: Theme.text
            elide: Text.ElideRight
            maximumLineCount: 2
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            text: card.author
            visible: text.length > 0
            color: Theme.secondaryText
            font.pointSize: Theme.fontSize * 0.9
            elide: Text.ElideRight
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 6

            // Progress / state
            Label {
                visible: card.status === "reading"
                text: Math.max(1, Math.round(card.percent * 100)) + "%"
                color: Theme.secondaryText
                font.pointSize: Theme.fontSize * 0.85
            }
            Rectangle {
                visible: card.status === "unread" && card.downloaded
                radius: 4
                color: Theme.selected
                implicitWidth: newLabel.implicitWidth + 10
                implicitHeight: newLabel.implicitHeight + 4
                Label {
                    id: newLabel
                    anchors.centerIn: parent
                    text: qsTr("NEW")
                    color: Theme.accent
                    font.pointSize: Theme.fontSize * 0.72
                    font.weight: Font.Bold
                    font.letterSpacing: 0.6
                }
            }
            Label {
                visible: card.status === "finished"
                text: qsTr("Finished")
                color: Theme.success
                font.pointSize: Theme.fontSize * 0.85
                font.weight: Font.DemiBold
            }
            Item { Layout.fillWidth: true }
            Icon {
                visible: !card.downloaded && !card.downloading
                name: "cloud-download"
                size: 16
                color: Theme.tertiaryText
                ToolTip.visible: cloudHover.hovered
                ToolTip.text: qsTr("In Google Drive — click to download")
                HoverHandler { id: cloudHover }
            }
        }
        // Thin progress bar for books in progress
        Rectangle {
            visible: card.status === "reading"
            Layout.fillWidth: true
            Layout.topMargin: 2
            height: 3
            radius: 1.5
            color: Theme.separator
            Rectangle {
                width: parent.width * Math.min(1, card.percent)
                height: parent.height
                radius: 1.5
                color: Theme.accent
            }
        }
    }
}
