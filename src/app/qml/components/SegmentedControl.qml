import QtQuick
import QtQuick.Controls
import Yomu
import Yomu.Core

// iOS-style segmented control. model: [{ label, value, icon? }]
Rectangle {
    id: root
    property var model: []
    property var value
    signal activated(var value)

    implicitHeight: 32
    implicitWidth: 260
    radius: 9
    color: Theme.dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(0, 0, 0, 0.06)

    readonly property int currentIndex: {
        for (let i = 0; i < model.length; ++i)
            if (model[i].value === value)
                return i
        return -1
    }

    Rectangle {
        id: thumb
        visible: root.currentIndex >= 0
        y: 2
        height: parent.height - 4
        width: (root.width - 4) / Math.max(1, root.model.length)
        x: 2 + Math.max(0, root.currentIndex) * width
        radius: 7
        color: Theme.dark ? "#636366" : "#FFFFFF"
        border.width: Theme.dark ? 0 : 0.5
        border.color: Qt.rgba(0, 0, 0, 0.06)
        Behavior on x { NumberAnimation { duration: Theme.animationNormal; easing.type: Easing.OutCubic } }
    }

    Row {
        anchors.fill: parent
        anchors.margins: 2
        Repeater {
            model: root.model
            delegate: AbstractButton {
                required property var modelData
                required property int index
                width: (root.width - 4) / Math.max(1, root.model.length)
                height: parent.height
                hoverEnabled: true
                Accessible.name: modelData.label
                onClicked: root.activated(modelData.value) // owner updates `value` (keeps bindings intact)
                contentItem: Item {
                    Row {
                        anchors.centerIn: parent
                        spacing: 5
                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: !!modelData.icon
                            name: modelData.icon || ""
                            size: 15
                            color: Theme.text
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.label
                            font.weight: index === root.currentIndex ? Font.DemiBold : Font.Normal
                            color: Theme.text
                        }
                    }
                }
                background: Rectangle {
                    radius: 7
                    color: parent.hovered && index !== root.currentIndex ? Theme.hover : "transparent"
                }
            }
        }
    }
}
