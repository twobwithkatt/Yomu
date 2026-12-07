import QtQuick
import org.kde.kirigami as Kirigami
import Yomu

// Thin rounded reading-progress bar (0..1).
Rectangle {
    id: bar
    property real value: 0
    property color fillColor: Kirigami.Theme.highlightColor
    implicitHeight: 4
    implicitWidth: Kirigami.Units.gridUnit * 6
    radius: height / 2
    color: Theme.withAlpha(Kirigami.Theme.textColor, 0.12)
    Rectangle {
        width: parent.width * Math.max(0, Math.min(1, bar.value))
        height: parent.height
        radius: parent.radius
        color: bar.fillColor
        Behavior on width { NumberAnimation { duration: Kirigami.Units.longDuration } }
    }
}
