import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Rounded text button: "filled" (accent), "tinted" or "plain".
AbstractButton {
    id: control
    property string kind: "filled"
    property string iconName
    property color accentColor: Theme.accent
    property bool busy: false

    implicitHeight: 36
    implicitWidth: Math.max(implicitHeight, row.implicitWidth + 32)
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text

    readonly property color fg: kind === "filled" ? Theme.accentText
                              : (kind === "danger" ? Theme.danger : (kind === "tinted" ? accentColor : Theme.text))

    background: Rectangle {
        radius: height / 2
        color: {
            if (control.kind === "filled")
                return control.down ? Qt.darker(control.accentColor, 1.15)
                     : (control.hovered ? Qt.lighter(control.accentColor, 1.08) : control.accentColor)
            if (control.kind === "tinted" || control.kind === "danger") {
                const c = control.kind === "danger" ? Theme.danger : control.accentColor
                return Qt.rgba(c.r, c.g, c.b, control.down ? 0.26 : (control.hovered ? 0.2 : 0.14))
            }
            return control.down ? Theme.pressed : (control.hovered ? Theme.hover : Theme.surfaceAlt)
        }
        border.width: control.visualFocus ? 2 : 0
        border.color: Theme.accent
        opacity: control.enabled ? 1 : 0.45
        Behavior on color { ColorAnimation { duration: Theme.animationFast } }
    }

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: 6
            BusyIndicator {
                visible: control.busy
                running: control.busy
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
            }
            Icon {
                visible: control.iconName.length > 0 && !control.busy
                name: control.iconName
                size: 16
                color: control.fg
            }
            Label {
                text: control.text
                color: control.fg
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
    }
}
