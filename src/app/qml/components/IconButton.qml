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
    property int iconSize: Kirigami.Units.iconSizes.smallMedium

    display: QQC2.AbstractButton.IconOnly
    text: tip
    icon.source: iconName ? Theme.icon(iconName) : ""
    icon.color: checked ? Kirigami.Theme.highlightColor : iconColor
    icon.width: iconSize
    icon.height: iconSize
    focusPolicy: Qt.TabFocus

    QQC2.ToolTip.visible: tip.length > 0 && hovered && !down
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    QQC2.ToolTip.text: tip
}
