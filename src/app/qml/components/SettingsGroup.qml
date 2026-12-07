import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Titled card holding SettingsRow items, separated by hairlines.
ColumnLayout {
    id: group
    property string title
    property string footer
    default property alias rows: card.data
    spacing: 6

    Label {
        visible: group.title.length > 0
        text: group.title
        color: Theme.secondaryText
        font.pointSize: Theme.fontSize * 0.9
        font.weight: Font.DemiBold
        Layout.leftMargin: 14
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: card.implicitHeight
        radius: Theme.radius + 2
        color: Theme.surface
        border.width: Theme.dark ? 0 : 1
        border.color: Theme.separator

        ColumnLayout {
            id: card
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: 0
        }
    }

    Label {
        visible: group.footer.length > 0
        text: group.footer
        color: Theme.secondaryText
        font.pointSize: Theme.fontSize * 0.85
        wrapMode: Text.Wrap
        textFormat: Text.StyledText
        linkColor: Theme.accent
        Layout.fillWidth: true
        Layout.leftMargin: 14
        Layout.rightMargin: 14
        onLinkActivated: (link) => App.openExternal(link)
        HoverHandler { cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
    }
}
