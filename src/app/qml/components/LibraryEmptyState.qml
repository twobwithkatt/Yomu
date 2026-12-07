import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu

ColumnLayout {
    id: state
    required property string iconName
    required property string title
    required property string description
    property alias actions: buttons.data

    spacing: Kirigami.Units.largeSpacing * 2

    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: Kirigami.Units.gridUnit * 4
        implicitHeight: implicitWidth
        radius: width / 2
        color: Theme.accentSurface
        Icon {
            anchors.centerIn: parent
            name: state.iconName
            size: Kirigami.Units.iconSizes.large
            color: Theme.accent
        }
    }
    QQC2.Label {
        Layout.fillWidth: true
        text: state.title
        color: Theme.ink
        font.family: Theme.serifFamily
        font.pointSize: Theme.fontSize * 2.1
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }
    QQC2.Label {
        Layout.fillWidth: true
        text: state.description
        color: Theme.secondary
        font.pointSize: Theme.fontSize * 1.05
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }
    GridLayout {
        id: buttons
        visible: children.length > 0
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: Kirigami.Units.smallSpacing
        columns: state.width < Kirigami.Units.gridUnit * 24 ? 1 : 2
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.smallSpacing * 2
    }
}
