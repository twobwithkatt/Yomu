import QtQuick
import QtQuick.Controls
import Yomu
import Yomu.Core

// Rounded search box with icon and clear button.
TextField {
    id: field
    property color textColor: Theme.text
    property color fieldColor: Theme.dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(0, 0, 0, 0.055)
    implicitWidth: 240
    implicitHeight: 34
    leftPadding: 34
    rightPadding: text.length > 0 ? 32 : 12
    verticalAlignment: TextInput.AlignVCenter
    color: textColor
    placeholderTextColor: Qt.rgba(textColor.r, textColor.g, textColor.b, 0.45)
    selectByMouse: true
    selectionColor: Theme.accent
    selectedTextColor: "white"

    background: Rectangle {
        radius: 9
        color: field.fieldColor
        border.width: field.activeFocus ? 2 : 0
        border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.55)
    }

    Icon {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        name: "search"
        size: 16
        color: Qt.rgba(field.textColor.r, field.textColor.g, field.textColor.b, 0.6)
    }

    IconButton {
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        visible: field.text.length > 0
        implicitWidth: 26
        implicitHeight: 26
        iconName: "close"
        iconSize: 14
        iconColor: Theme.secondaryText
        tip: qsTr("Clear")
        onClicked: field.clear()
    }

    Keys.onEscapePressed: (event) => {
        if (text.length > 0) {
            clear()
            event.accepted = true
        } else {
            event.accepted = false
        }
    }
}
