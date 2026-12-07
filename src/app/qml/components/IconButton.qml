import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import Yomu

// Flat tool button showing a bundled icon, with tooltip.
QQC2.ToolButton {
    id: control
    property string iconName
    property string tip
    property color iconColor: Kirigami.Theme.textColor
    property color activeIconColor: Kirigami.Theme.highlightColor
    property int iconSize: Kirigami.Units.iconSizes.smallMedium

    display: QQC2.AbstractButton.IconOnly
    text: tip
    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    padding: Kirigami.Units.largeSpacing

    contentItem: Item {
        implicitWidth: control.iconSize
        implicitHeight: control.iconSize
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: control.iconSize
            color: control.checked ? control.activeIconColor : control.iconColor
            opacity: control.enabled ? 1 : 0.42
        }
    }
    background: Rectangle {
        radius: 8
        color: Theme.withAlpha(control.iconColor, control.down ? 0.15 : control.hovered ? 0.08 : 0)
        border.width: control.visualFocus ? 2 : 0
        border.color: control.activeIconColor
    }

    QQC2.ToolTip.visible: tip.length > 0 && hovered && !down
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    QQC2.ToolTip.text: tip
}
