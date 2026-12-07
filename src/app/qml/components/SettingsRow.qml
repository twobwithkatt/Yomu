import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// One row in a SettingsGroup: icon, title/subtitle and a trailing control.
Item {
    id: row
    property string iconName
    property color iconBackground: Theme.accent
    property string title
    property string subtitle
    property bool showSeparator: true
    default property alias trailing: trailingBox.data

    Layout.fillWidth: true
    implicitHeight: Math.max(52, content.implicitHeight + 20)

    RowLayout {
        id: content
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 12

        Rectangle {
            visible: row.iconName.length > 0
            Layout.preferredWidth: 28
            Layout.preferredHeight: 28
            radius: 7
            color: row.iconBackground
            Icon {
                anchors.centerIn: parent
                name: row.iconName
                size: 17
                color: "white"
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Label {
                Layout.fillWidth: true
                text: row.title
                color: Theme.text
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: row.subtitle.length > 0
                text: row.subtitle
                color: Theme.secondaryText
                font.pointSize: Theme.fontSize * 0.88
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }
        }

        RowLayout {
            id: trailingBox
            spacing: 8
        }
    }

    Rectangle {
        visible: row.showSeparator
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: row.iconName.length > 0 ? 54 : 14
        height: 1
        color: Theme.separator
    }
}
