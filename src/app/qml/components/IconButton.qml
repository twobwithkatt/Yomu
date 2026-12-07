import QtQuick
import QtQuick.Controls
import Yomu
import Yomu.Core

// Flat round icon button with hover feedback and tooltip.
AbstractButton {
    id: control
    property string iconName
    property string tip
    property color iconColor: Theme.text
    property color hoverColor: Theme.hover
    property color pressedColor: Theme.pressed
    property int iconSize: 20
    property bool round: true

    implicitWidth: 36
    implicitHeight: 36
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: tip

    background: Rectangle {
        radius: control.round ? width / 2 : Theme.radiusSmall
        color: control.down ? control.pressedColor
             : (control.checked ? Theme.selected
             : (control.hovered ? control.hoverColor : "transparent"))
        border.width: control.visualFocus ? 2 : 0
        border.color: Theme.accent
        Behavior on color { ColorAnimation { duration: Theme.animationFast } }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: control.iconSize
            color: control.checked ? Theme.accent : control.iconColor
            opacity: control.enabled ? 1 : 0.35
        }
    }

    ToolTip.visible: tip.length > 0 && hovered && !down
    ToolTip.delay: 600
    ToolTip.text: tip
}
