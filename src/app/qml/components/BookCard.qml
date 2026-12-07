import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu

// Grid / shelf cell: cover + title + author + reading state.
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
    property real coverWidth: Kirigami.Units.gridUnit * 8

    signal open()
    signal contextMenuRequested(real x, real y)

    implicitWidth: coverWidth
    implicitHeight: coverWidth * 1.5 + info.implicitHeight + Kirigami.Units.largeSpacing

    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: title
    Keys.onReturnPressed: card.open()
    Keys.onSpacePressed: card.open()

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: card.open()
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (eventPoint) => card.contextMenuRequested(eventPoint.position.x, eventPoint.position.y)
    }

    Item {
        id: coverArea
        width: card.coverWidth
        height: card.coverWidth * 1.5

        BookCover {
            width: parent.width
            height: parent.height
            source: card.coverUrl
            title: card.title
            author: card.author
            elevation: hover.hovered || card.activeFocus ? 1.0 : 0.35
            transform: Translate {
                y: hover.hovered || card.activeFocus ? -4 : 0
                Behavior on y { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
            }
            Behavior on elevation { NumberAnimation { duration: Kirigami.Units.longDuration } }
        }

        // Download overlay
        Rectangle {
            anchors.fill: parent
            radius: Kirigami.Units.cornerRadius
            color: Qt.rgba(0, 0, 0, 0.45)
            visible: card.downloading
            ColumnLayout {
                anchors.centerIn: parent
                QQC2.BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: card.downloading }
                QQC2.Label {
                    Layout.alignment: Qt.AlignHCenter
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
        anchors.topMargin: Kirigami.Units.largeSpacing
        width: card.coverWidth
        spacing: 2

        QQC2.Label {
            Layout.fillWidth: true
            text: card.title
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            maximumLineCount: 2
            wrapMode: Text.Wrap
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: card.author
            visible: text.length > 0
            color: Kirigami.Theme.disabledTextColor
            font: Kirigami.Theme.smallFont
            elide: Text.ElideRight
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            spacing: Kirigami.Units.smallSpacing

            QQC2.Label {
                visible: card.status === "reading"
                text: Math.max(1, Math.round(card.percent * 100)) + "%"
                color: Kirigami.Theme.disabledTextColor
                font: Kirigami.Theme.smallFont
            }
            Rectangle {
                visible: card.status === "unread" && card.downloaded
                radius: Kirigami.Units.cornerRadius / 2
                color: Kirigami.Theme.highlightColor
                implicitWidth: newLabel.implicitWidth + Kirigami.Units.largeSpacing
                implicitHeight: newLabel.implicitHeight + 2
                QQC2.Label {
                    id: newLabel
                    anchors.centerIn: parent
                    text: qsTr("NEW")
                    color: Kirigami.Theme.highlightedTextColor
                    font.pointSize: Kirigami.Theme.smallFont.pointSize * 0.9
                    font.weight: Font.Bold
                    font.letterSpacing: 0.6
                }
            }
            QQC2.Label {
                visible: card.status === "finished"
                text: qsTr("Finished")
                color: Kirigami.Theme.positiveTextColor
                font: Kirigami.Theme.smallFont
            }
            Item { Layout.fillWidth: true }
            Icon {
                visible: !card.downloaded && !card.downloading
                name: "cloud-download"
                size: Kirigami.Units.iconSizes.small
                color: Kirigami.Theme.disabledTextColor
                QQC2.ToolTip.visible: cloudHover.hovered
                QQC2.ToolTip.text: qsTr("In Google Drive — click to download")
                HoverHandler { id: cloudHover }
            }
        }
        ReadingProgress {
            visible: card.status === "reading"
            Layout.fillWidth: true
            Layout.topMargin: 2
            value: card.percent
        }
    }
}
