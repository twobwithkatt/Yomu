import QtQuick
import QtQuick.Controls.impl as Impl
import Yomu

// Monochrome SVG icon (qml/icons/<name>.svg) tinted with `color`.
Item {
    id: root
    property string name
    property int size: 20
    property color color: Theme.text
    implicitWidth: size
    implicitHeight: size
    width: size
    height: size

    Impl.IconImage {
        anchors.fill: parent
        source: root.name ? Theme.icon(root.name) : ""
        sourceSize: Qt.size(root.size, root.size)
        color: root.color
        fillMode: Image.PreserveAspectFit
    }
}
