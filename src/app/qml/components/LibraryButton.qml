import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu

QQC2.Button {
    id: control
    property string iconName
    property bool primary: false
    readonly property color buttonInk: primary ? Theme.primaryButtonInk : Theme.ink
    readonly property color fill: primary ? Theme.primaryButton : Theme.surface

    spacing: Kirigami.Units.smallSpacing * 2
    horizontalPadding: Kirigami.Units.largeSpacing * 2
    verticalPadding: Kirigami.Units.largeSpacing
    hoverEnabled: true
    contentItem: RowLayout {
        spacing: control.spacing
        Icon {
            visible: control.iconName.length > 0
            name: control.iconName
            color: control.buttonInk
        }
        Text {
            text: control.text
            color: control.buttonInk
            font.family: control.font.family
            font.pointSize: Theme.fontSize
            font.weight: Font.DemiBold
        }
    }
    background: Rectangle {
        radius: 9
        color: Qt.tint(control.fill, Theme.withAlpha(control.buttonInk,
                     control.down ? 0.16 : control.hovered ? 0.08 : 0))
        border.width: control.visualFocus ? 2 : control.primary ? 0 : 1
        border.color: control.visualFocus ? (control.primary ? control.buttonInk : Theme.accent) : Theme.divider
    }
}
