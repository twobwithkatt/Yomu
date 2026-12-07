import QtQuick
import org.kde.kirigami as Kirigami
import Yomu

// Bundled monochrome SVG icon (qml/icons/<name>.svg) tinted with `color`.
Kirigami.Icon {
    property string name
    property int size: Kirigami.Units.iconSizes.smallMedium
    source: name ? Theme.icon(name) : ""
    isMask: true
    color: Kirigami.Theme.textColor
    implicitWidth: size
    implicitHeight: size
}
