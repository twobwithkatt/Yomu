import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

ColumnLayout {
    id: root
    property string iconName: "library"
    property string title
    property string text
    default property alias actions: actionRow.data
    spacing: 14

    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        width: 84
        height: 84
        radius: 42
        color: Theme.selected
        Icon {
            anchors.centerIn: parent
            name: root.iconName
            size: 40
            color: Theme.accent
        }
    }
    Label {
        Layout.alignment: Qt.AlignHCenter
        text: root.title
        font.pointSize: Theme.fontSize * 1.5
        font.weight: Font.Bold
        color: Theme.text
        horizontalAlignment: Text.AlignHCenter
    }
    Label {
        Layout.alignment: Qt.AlignHCenter
        Layout.maximumWidth: 440
        text: root.text
        color: Theme.secondaryText
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        lineHeight: 1.15
    }
    RowLayout {
        id: actionRow
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 6
        spacing: 10
    }
}
